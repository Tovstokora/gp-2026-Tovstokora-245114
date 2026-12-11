#include "project/Project.h"
#include <glad/glad.h>
#include <imgui.h>
#include <cstdio>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>
#include <cmath>
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <chrono>
#include <cfloat>
#include <GLFW/glfw3.h>
#ifdef OPENGLGP_DEBUG_BUILD


namespace
{
    
    void APIENTRY projectDebugCallback(
        GLenum,
        GLenum type,
        GLuint id,
        GLenum severity,
        GLsizei,
        const GLchar* message,
        const void*) noexcept
    {
        
        const bool isError =
            type == GL_DEBUG_TYPE_ERROR ||
            severity == GL_DEBUG_SEVERITY_HIGH;

        
        if (!isError &&
            severity == GL_DEBUG_SEVERITY_NOTIFICATION)
        {
            return;
        }

        
        std::fprintf(
            stderr,
            "OpenGL %s [id=%u]: %s\n",
            isError ? "blad" : "komunikat",
            id,
            message);
    }
}

#endif

namespace openglgp::project
{
    void Project::renderShadowMap()
    {
        if (!m_directionalEnabled) return;

        const glm::mat4 terrainModel = m_terrainNode.worldMatrix();
        const glm::vec3 center = glm::vec3(terrainModel[3]);

        const float terrainScale = glm::max(
            glm::length(glm::vec3(terrainModel[0])),
            glm::max(
                glm::length(glm::vec3(terrainModel[1])),
                glm::length(glm::vec3(terrainModel[2]))));

        const float radius =
            (0.75f * m_params.worldSize + m_params.amplitude + 20.0f)
            * terrainScale;

        const glm::vec3 direction =
            glm::normalize(m_directionalDirection);

        glm::vec3 up(0.0f, 1.0f, 0.0f);

        if (std::abs(glm::dot(direction, up)) > 0.99f)
        {
            up = glm::vec3(1.0f, 0.0f, 0.0f);
        }

        const glm::vec3 lightPosition =
            center - direction * radius * 2.0f;

        const glm::mat4 lightView =
            glm::lookAt(lightPosition, center, up);

        const glm::mat4 lightProjection = glm::ortho(
            -radius, radius,
            -radius, radius,
            0.1f, radius * 4.0f);

        m_lightSpaceMatrix = lightProjection * lightView;

        glBindFramebuffer(
            GL_FRAMEBUFFER, m_shadowMap.framebuffer());

        glViewport(
            0, 0, m_shadowMap.size(), m_shadowMap.size());

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glClear(GL_DEPTH_BUFFER_BIT);

        glBindBufferBase(
            GL_SHADER_STORAGE_BUFFER,
            1,
            m_rockInstances.id());

        m_shadowShader.use();

        m_shadowShader.setMat4(
            "uLightSpaceMatrix", m_lightSpaceMatrix);

        m_shadowShader.setInt("uInstanced", 0);
        m_shadowShader.setMat4("uModel", terrainModel);

        m_terrain.draw();
        ++m_drawCalls;

        SceneNode* castleParts[] = {
            &m_bodyNode,
            &m_mastNode,
            &m_flagNode,
            &m_shuttersNode
        };

        for (const SceneNode* node : castleParts)
        {
            const glm::mat4 model =
                glm::translate(node->worldMatrix(), -node->pivot);

            m_castle.drawParts(m_shadowShader, model, node->parts);
            m_drawCalls += static_cast<int>(node->parts.size());
        }

        m_shadowShader.setInt("uInstanced", 1);
        m_shadowShader.setMat4("uModel", terrainModel);

        m_rockVao.bind();

        glDrawElementsInstanced(
            GL_TRIANGLES,
            m_rockIndexCount,
            GL_UNSIGNED_INT,
            nullptr,
            m_instanceCount);

        m_rockVao.unbind();

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        ++m_drawCalls;
    }
    void Project::initializeRocks()
    {
        m_rockShader = gl::GLShaderProgram::fromFiles(
            "res/shaders/rocks.vert",
            "res/shaders/model.frag",
            "rocks.program");

        Assimp::Importer importer;

        const aiScene* scene = importer.ReadFile(
            "res/models/Free_rock/Free_rock.obj",
            aiProcess_Triangulate |
            aiProcess_JoinIdenticalVertices |
            aiProcess_GenSmoothNormals |
            aiProcess_FlipUVs |
            aiProcess_PreTransformVertices |
            aiProcess_ValidateDataStructure);

        if (!scene || !scene->HasMeshes() ||
            (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE))
        {
            throw std::runtime_error(
                std::string("Cannot load rock: ") +
                importer.GetErrorString());
        }

        std::vector<MeshVertex> vertices;
        std::vector<std::uint32_t> indices;

        for (unsigned int i = 0; i < scene->mNumMeshes; ++i)
        {
            const aiMesh* mesh = scene->mMeshes[i];

            if (!mesh->HasPositions() ||
                !mesh->HasNormals() ||
                !mesh->HasTextureCoords(0))
            {
                throw std::runtime_error(
                    "Rock must contain positions, normals and UV.");
            }

            const std::uint32_t offset =
                static_cast<std::uint32_t>(vertices.size());

            for (unsigned int j = 0; j < mesh->mNumVertices; ++j)
            {
                MeshVertex vertex{};

                vertex.position = glm::vec3(
                    mesh->mVertices[j].x,
                    mesh->mVertices[j].y,
                    mesh->mVertices[j].z);

                vertex.normal = glm::vec3(
                    mesh->mNormals[j].x,
                    mesh->mNormals[j].y,
                    mesh->mNormals[j].z);

                vertex.uv = glm::vec2(
                    mesh->mTextureCoords[0][j].x,
                    mesh->mTextureCoords[0][j].y);

                vertices.push_back(vertex);
            }

            for (unsigned int j = 0; j < mesh->mNumFaces; ++j)
            {
                const aiFace& face = mesh->mFaces[j];

                if (face.mNumIndices != 3)
                {
                    throw std::runtime_error(
                        "Rock contains non-triangle geometry.");
                }

                for (unsigned int k = 0; k < 3; ++k)
                    indices.push_back(offset + face.mIndices[k]);
            }
        }

        if (vertices.empty() || indices.empty())
            throw std::runtime_error("Rock geometry is empty.");

        glm::vec3 minimum = vertices.front().position;
        glm::vec3 maximum = minimum;

        for (const MeshVertex& vertex : vertices)
        {
            minimum = glm::min(minimum, vertex.position);
            maximum = glm::max(maximum, vertex.position);
        }

        const float height = maximum.y - minimum.y;

        if (height < 0.000001f)
            throw std::runtime_error("Rock height is zero.");

        const glm::vec3 origin(
            (minimum.x + maximum.x) * 0.5f,
            minimum.y,
            (minimum.z + maximum.z) * 0.5f);

        for (MeshVertex& vertex : vertices)
        {
            vertex.position = (vertex.position - origin) / height;
        }

        m_rockIndexCount = static_cast<GLsizei>(indices.size());

        std::printf(
            "Rock: %zu vertices, %zu triangles\n",
            vertices.size(),
            indices.size() / 3);
        m_rockTexture = gl::GLTexture2D::fromFile(
            "res/models/Free_rock/Free_rock_tex/Free_rock_Base_Color.jpg",
            true,
            "rocks.baseColor");
        m_rockVbo = gl::GLBuffer(
            vertices.data(),
            vertices.size() * sizeof(MeshVertex),
            "rocks.VBO");

        m_rockEbo = gl::GLBuffer(
            indices.data(),
            indices.size() * sizeof(std::uint32_t),
            "rocks.EBO");

        m_rockVao = gl::GLVertexArray();
        m_rockVao.setLabel("rocks.VAO");

        m_rockVao.bindVertexBuffer(
            0, m_rockVbo.id(), 0, sizeof(MeshVertex));

        m_rockVao.bindElementBuffer(m_rockEbo.id());

        m_rockVao.attribFormat(
            0, 3, GL_FLOAT, GL_FALSE,
            offsetof(MeshVertex, position));
        m_rockVao.attribBinding(0, 0);
        m_rockVao.enableAttrib(0);

        m_rockVao.attribFormat(
            1, 3, GL_FLOAT, GL_FALSE,
            offsetof(MeshVertex, normal));
        m_rockVao.attribBinding(1, 0);
        m_rockVao.enableAttrib(1);

        m_rockVao.attribFormat(
            2, 2, GL_FLOAT, GL_FALSE,
            offsetof(MeshVertex, uv));
        m_rockVao.attribBinding(2, 0);
        m_rockVao.enableAttrib(2);

        generateRockInstances();
    }
    void Project::generateRockInstances()
    {
        std::mt19937 random(m_generator.seed());

        const float randomMax =
            static_cast<float>(std::mt19937::max());

        const float half = m_params.worldSize * 0.5f;

        std::vector<glm::vec4> instances;
        instances.reserve(m_maxInstances);

        for (int i = 0; i < m_maxInstances; ++i)
        {
            const float rx = static_cast<float>(random()) / randomMax;
            const float rz = static_cast<float>(random()) / randomMax;
            const float rs = static_cast<float>(random()) / randomMax;

            const float x = -half + rx * m_params.worldSize;
            const float z = -half + rz * m_params.worldSize;
            const float y = m_terrain.heightAt(x, z);
            const float scale = 1.0f + rs * 2.0f;

            instances.push_back(glm::vec4(x, y, z, scale));
        }

        m_rockInstances = gl::GLBuffer(
            instances.data(),
            instances.size() * sizeof(glm::vec4),
            "rocks.instances");
    }
    void Project::drawRocks()
    {
        const glm::mat4 model = m_terrainNode.worldMatrix();

        m_rockShader.use();
        setLighting(m_rockShader);

        m_rockShader.setMat4("uModel", model);

        m_rockShader.setMat3(
            "uNormalMatrix",
            glm::transpose(glm::inverse(glm::mat3(model))));

        m_rockShader.setVec3("uColor", glm::vec3(1.0f));
        m_rockShader.setInt("uHasTexture", 1);
        m_rockTexture.bind(0);
        glBindBufferBase(
            GL_SHADER_STORAGE_BUFFER,
            1,
            m_rockInstances.id());

        m_rockVao.bind();

        glDrawElementsInstanced(
            GL_TRIANGLES,
            m_rockIndexCount,
            GL_UNSIGNED_INT,
            nullptr,
            m_instanceCount);

        m_rockVao.unbind();
        ++m_drawCalls;
    }
    void Project::drawLightMarkers() const
    {
        if (!m_showLightMarkers) return;

        m_markerShader.use();
        

        m_markerVao.bind();

        const glm::vec3 positions[] = {
            m_pointPosition,
            m_spotPosition
        };

        const glm::vec3 colors[] = {
            m_pointColor,
            m_spotColor
        };

        const bool enabled[] = {
            m_pointEnabled,
            m_spotEnabled
        };

        for (int i = 0; i < 2; ++i)
        {
            if (!enabled[i]) continue;

            const glm::mat4 model = glm::translate(
                glm::mat4(1.0f), positions[i]);

            m_markerShader.setMat4("uModel", model);
            m_markerShader.setVec3("uColor", colors[i]);

            glDrawArrays(GL_LINES, 0, 6);
        }

        const glm::vec3 arrowPositions[] = {
            glm::vec3(0.0f, 22.0f, 0.0f),
            m_spotPosition
        };

        const glm::vec3 directions[] = {
            m_directionalDirection,
            m_spotDirection
        };

        const glm::vec3 arrowColors[] = {
            m_directionalColor,
            m_spotColor
        };

        const bool arrowEnabled[] = {
            m_directionalEnabled,
            m_spotEnabled
        };

        for (int i = 0; i < 2; ++i)
        {
            if (!arrowEnabled[i]) continue;

            const glm::vec3 direction = glm::normalize(directions[i]);

            glm::vec3 up(0.0f, 1.0f, 0.0f);

            if (std::abs(glm::dot(direction, up)) > 0.99f)
            {
                up = glm::vec3(1.0f, 0.0f, 0.0f);
            }

            glm::mat4 model = glm::inverse(glm::lookAt(
                arrowPositions[i],
                arrowPositions[i] + direction,
                up));

            model = glm::scale(model, glm::vec3(3.0f));

            m_markerShader.setMat4("uModel", model);
            m_markerShader.setVec3("uColor", arrowColors[i]);

            glDrawArrays(GL_LINES, 6, 6);
        }

        m_markerVao.unbind();
    }
    void Project::initializeLightMarkers()
    {
        m_markerShader = gl::GLShaderProgram::fromFiles(
            "res/shaders/light-marker.vert",
            "res/shaders/light-marker.frag",
            "light-marker.program");

        const glm::vec3 vertices[] = {
            // Krzyzyk: trzy odcinki.
            {-0.3f, 0.0f, 0.0f},
            { 0.3f, 0.0f, 0.0f},

            {0.0f, -0.3f, 0.0f},
            {0.0f,  0.3f, 0.0f},

            {0.0f, 0.0f, -0.3f},
            {0.0f, 0.0f,  0.3f},

            // Strzalka skierowana wzdluz lokalnego -Z.
            {0.0f, 0.0f,  0.0f},
            {0.0f, 0.0f, -1.0f},

            {0.0f,  0.0f, -1.0f},
            {0.15f, 0.0f, -0.8f},

            { 0.0f,  0.0f, -1.0f},
            {-0.15f, 0.0f, -0.8f}
        };

        m_markerVbo = gl::GLBuffer(
            vertices, sizeof(vertices), "light-marker.VBO");

        m_markerVao = gl::GLVertexArray();
        m_markerVao.setLabel("light-marker.VAO");

        m_markerVao.bindVertexBuffer(
            0, m_markerVbo.id(), 0, sizeof(glm::vec3));

        m_markerVao.attribFormat(0, 3, GL_FLOAT, GL_FALSE, 0);
        m_markerVao.attribBinding(0, 0);
        m_markerVao.enableAttrib(0);
    }
   
    void Project::ensureInitialized()
    {
        if (m_initialized) return;

#ifdef OPENGLGP_DEBUG_BUILD
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(projectDebugCallback, nullptr);
#endif

        m_camera.init();

        m_shader = gl::GLShaderProgram::fromFiles(
            "res/shaders/terrain.vert",
            "res/shaders/terrain.frag",
            "terrain.program");

        m_terrainTexture = gl::GLTexture2D::fromFile(
            "res/textures/terrain-test.png", true, "terrain.texture");

        m_terrain.initialize(m_generator, m_params);

        m_modelShader = gl::GLShaderProgram::fromFiles(
            "res/shaders/model.vert",
            "res/shaders/model.frag",
            "model.program");

        m_castle.loadFromFile("res/models/castle-tower/castle-tower.obj");
        

        m_terrainNode.parent = &m_worldNode;
        m_castleNode.parent = &m_terrainNode;

        m_castleNode.position.y = m_generator.height(0.0f, 0.0f, m_params);
        setupCastleParts();
        m_frameUbo = gl::GLBuffer(
            nullptr,
            sizeof(FrameData),
            "frame.UBO",
            GL_DYNAMIC_STORAGE_BIT);
        initializeRocks();
        m_shadowMap.resize(2048);
        m_shadowShader = gl::GLShaderProgram::fromFiles(
            "res/shaders/shadow.vert",
            "res/shaders/shadow.frag",
            "shadow.program");
        m_gpuTimer.initialize();
        glfwSwapInterval(m_vsync ? 1 : 0);

        m_glVendor =
            reinterpret_cast<const char*>(glGetString(GL_VENDOR));

        m_glRenderer =
            reinterpret_cast<const char*>(glGetString(GL_RENDERER));

        m_glVersion =
            reinterpret_cast<const char*>(glGetString(GL_VERSION));
        m_initialized = true;
        
        initializeLightMarkers();
    }
    void Project::setupCastleParts()
    {
        m_bodyNode.parent = &m_castleNode;
        m_mastNode.parent = &m_bodyNode;
        m_flagNode.parent = &m_mastNode;
        m_shuttersNode.parent = &m_bodyNode;

        // Punkty obrotu w ukladzie wspolrzednych modelu.
        m_mastNode.pivot = glm::vec3(0.0f, 14.55f, -0.235f);
        m_flagNode.pivot = glm::vec3(0.02f, 16.10f, -0.235f);
        m_shuttersNode.pivot = glm::vec3(0.0f, 6.375f, 2.49f);

        m_mastNode.position = m_mastNode.pivot;
        m_flagNode.position = m_flagNode.pivot - m_mastNode.pivot;
        m_shuttersNode.position = m_shuttersNode.pivot;

        m_bodyNode.parts.clear();
        m_mastNode.parts.clear();
        m_flagNode.parts.clear();
        m_shuttersNode.parts.clear();

        for (unsigned int i = 0; i < m_castle.partCount(); ++i)
        {
            const std::string& material = m_castle.partMaterial(i);

            if (material == "castle-tower_gold_x")
                m_mastNode.parts.push_back(i);
            else if (material == "castle-tower_pennant_x")
                m_flagNode.parts.push_back(i);
            else if (material == "castle-tower_shutter_x")
                m_shuttersNode.parts.push_back(i);
            else
                m_bodyNode.parts.push_back(i);
        }

        if (m_bodyNode.parts.empty() || m_mastNode.parts.empty() ||
            m_flagNode.parts.empty() || m_shuttersNode.parts.empty())
        {
            throw std::runtime_error(
                "Castle parts not found. Check material names.");
        }

    }
    void Project::setLighting(const gl::GLShaderProgram& shader) const
    {
        

        shader.setVec3("uLightDirection", m_directionalDirection);
        shader.setVec3("uLightColor", m_directionalColor);
        shader.setInt("uLightEnabled", m_directionalEnabled);
        shader.setInt("uPointEnabled", m_pointEnabled);
        shader.setVec3("uPointPosition", m_pointPosition);

        shader.setVec3(
            "uPointColor",
            m_pointColor * m_pointIntensity);

        shader.setVec3("uBaseColor", m_baseColor);

        glProgramUniform1f(
            shader.id(),
            glGetUniformLocation(shader.id(), "uShininess"),
            m_shininess);
        shader.setInt("uSpotEnabled", m_spotEnabled);
        shader.setVec3("uSpotPosition", m_spotPosition);
        shader.setVec3("uSpotDirection", m_spotDirection);

        shader.setVec3(
            "uSpotColor",
            m_spotColor * m_spotIntensity);

        shader.setFloat(
            "uSpotInnerCos",
            glm::cos(glm::radians(m_spotInnerAngle)));

        shader.setFloat(
            "uSpotOuterCos",
            glm::cos(glm::radians(m_spotOuterAngle)));
        shader.setMat4("uLightSpaceMatrix", m_lightSpaceMatrix);
        shader.setFloat("uShadowBias", m_shadowBias);
    }
    void Project::update(const framework::FrameContext& frame)
    {
        ensureInitialized();

        m_camera.update(
            frame.window,
            static_cast<float>(frame.deltaSeconds),
            frame.uiWantsMouse,
            frame.uiWantsKeyboard);

        if (!m_animationPaused)
        {
            m_animationTime +=
                static_cast<float>(frame.deltaSeconds) * m_animationSpeed;
        }

        m_flagNode.animationRotationY =
            15.0f * std::sin(2.0f * m_animationTime);
    }

    void Project::render(const framework::FrameContext& frame)
    {
        ensureInitialized();

        m_drawCalls = 0;
        m_framebufferWidth = frame.framebufferWidth;
        m_framebufferHeight = frame.framebufferHeight;

        m_gpuTimer.beginFrame();

        const auto cpuStart = std::chrono::steady_clock::now();

        m_gpuTimer.begin(gl::GpuTimer::Shadow);
        renderShadowMap();
        m_gpuTimer.end(gl::GpuTimer::Shadow);

        m_gpuTimer.begin(gl::GpuTimer::Main);

        glBindTextureUnit(1, m_shadowMap.texture());

        glViewport(
            0,
            0,
            frame.framebufferWidth,
            frame.framebufferHeight);

        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glEnable(GL_FRAMEBUFFER_SRGB);

        glClearColor(0.55f, 0.68f, 0.82f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        if (m_wireframe)
        {
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        }

        const float aspect =
            static_cast<float>(frame.framebufferWidth) /
            static_cast<float>(frame.framebufferHeight);

        const glm::mat4 model = m_terrainNode.worldMatrix();
        const glm::mat4 view = m_camera.viewMatrix();

        const glm::mat4 projection =
            m_camera.projectionMatrix(aspect);

        FrameData frameData{};
        frameData.view = view;
        frameData.projection = projection;
        frameData.cameraPosition =
            glm::vec4(m_camera.position(), 1.0f);

        glNamedBufferSubData(
            m_frameUbo.id(),
            0,
            sizeof(FrameData),
            &frameData);

        glBindBufferBase(
            GL_UNIFORM_BUFFER,
            0,
            m_frameUbo.id());

        m_shader.use();
        setLighting(m_shader);

        m_shader.setMat4("uModel", model);

        m_shader.setMat3(
            "uNormalMatrix",
            glm::transpose(glm::inverse(glm::mat3(model))));

        m_terrainTexture.bind(0);
        m_terrain.draw();
        ++m_drawCalls;

        m_modelShader.use();
        setLighting(m_modelShader);

        SceneNode* castleParts[] = {
            &m_bodyNode,
            &m_mastNode,
            &m_flagNode,
            &m_shuttersNode
        };

        for (const SceneNode* node : castleParts)
        {
            const glm::mat4 partModel =
                glm::translate(node->worldMatrix(), -node->pivot);

            m_castle.drawParts(
                m_modelShader, partModel, node->parts);

            m_drawCalls += static_cast<int>(node->parts.size());
        }

        drawRocks();
        drawLightMarkers();

        if (m_showLightMarkers)
        {
            if (m_pointEnabled)
                ++m_drawCalls;

            if (m_spotEnabled)
                m_drawCalls += 2;

            if (m_directionalEnabled)
                ++m_drawCalls;
        }

        glDisable(GL_FRAMEBUFFER_SRGB);

        if (m_wireframe)
        {
            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        m_gpuTimer.end(gl::GpuTimer::Main);

        const auto cpuEnd = std::chrono::steady_clock::now();

        const float cpuMs =
            std::chrono::duration<float, std::milli>(
                cpuEnd - cpuStart).count();

        m_cpuSum -= m_cpuTimes[m_cpuWriteIndex];
        m_cpuTimes[m_cpuWriteIndex] = cpuMs;
        m_cpuSum += cpuMs;

        m_cpuWriteIndex = (m_cpuWriteIndex + 1) % m_historySize;

        if (m_cpuFrameCount < m_historySize)
            ++m_cpuFrameCount;
    }
    void Project::drawGui()
    {
        ImGui::SetNextWindowPos(
            ImVec2(16.0f, 16.0f),
            ImGuiCond_FirstUseEver);

        ImGui::SetNextWindowSize(
            ImVec2(380.0f, 360.0f),
            ImGuiCond_FirstUseEver);

        bool terrainChanged = false;

        if (ImGui::Begin("Tundra"))
        {
                        ImGui::SeparatorText("Performance");
                        ImGui::Text(
                            "CPU samples: %d / %d",
                            m_cpuFrameCount,
                            m_historySize);

                        ImGui::Text(
                            "GPU samples: %d / 100",
                            m_gpuTimer.samples());
                        if (ImGui::Button("Experiment setup"))
                        {
                            glfwSetWindowSize(
                                glfwGetCurrentContext(), 1280, 720);

                            m_camera.reset();
                            m_camera.setFov(60.0f);

                            m_vsync = false;
                            glfwSwapInterval(0);

                            m_wireframe = false;
                            m_showLightMarkers = false;
                        }
                        if (ImGui::Button("Reset measurements"))
                        {
                            m_cpuTimes.fill(0.0f);
                            m_cpuWriteIndex = 0;
                            m_cpuFrameCount = 0;
                            m_cpuSum = 0.0f;

                            m_gpuTimer.resetHistory();
                        }
                        if (ImGui::Checkbox("VSync", &m_vsync))
                        {
                            glfwSwapInterval(m_vsync ? 1 : 0);
                        }

                        ImGui::Text(
                            "Framebuffer: %d x %d",
                            m_framebufferWidth,
                            m_framebufferHeight);

                        ImGui::Text("GL_VENDOR: %s", m_glVendor);
                        ImGui::Text("GL_RENDERER: %s", m_glRenderer);
                        ImGui::TextWrapped("GL_VERSION: %s", m_glVersion);

                        ImGui::Text("Scene draw calls: %d", m_drawCalls);
                        if (m_gpuTimer.samples() == 100)
                        {
                            ImGui::Text(
                                "GPU shadow mean: %.3f ms",
                                m_gpuTimer.average(gl::GpuTimer::Shadow));

                            ImGui::Text(
                                "GPU main mean: %.3f ms",
                                m_gpuTimer.average(gl::GpuTimer::Main));

                            ImGui::Text(
                                "GPU frame mean: %.3f ms",
                                m_gpuTimer.average(gl::GpuTimer::Frame));
                        }
                        else
                        {
                            ImGui::Text(
                                "Collecting GPU samples: %d / 100",
                                m_gpuTimer.samples());
                        }

                        if (m_gpuTimer.samples() > 0)
                        {
                            ImGui::PlotLines(
                                "GPU frame (ms)",
                                m_gpuTimer.history(gl::GpuTimer::Frame),
                                m_gpuTimer.samples(),
                                m_gpuTimer.offset(),
                                nullptr,
                                0.0f,
                                FLT_MAX,
                                ImVec2(0.0f, 80.0f));
                        }
            if (m_cpuFrameCount == m_historySize)
            {
                ImGui::Text(
                    "CPU mean (100 frames): %.3f ms",
                    m_cpuSum / m_historySize);
            }
            else
            {
                ImGui::Text(
                    "Collecting CPU samples: %d / %d",
                    m_cpuFrameCount,
                    m_historySize);
            }

            if (m_cpuFrameCount > 0)
            {
                const int offset =
                    m_cpuFrameCount == m_historySize
                    ? m_cpuWriteIndex
                    : 0;

                ImGui::PlotLines(
                    "CPU (ms)",
                    m_cpuTimes.data(),
                    m_cpuFrameCount,
                    offset,
                    nullptr,
                    0.0f,
                    FLT_MAX,
                    ImVec2(0.0f, 80.0f));
            }


            ImGui::Text("Instances: %d", m_instanceCount);
            ImGui::SeparatorText("Scene");

            SceneNode* nodes[] = {
                &m_worldNode,
                &m_terrainNode,
                &m_castleNode,
                &m_bodyNode,
                &m_mastNode,
                &m_flagNode,
                &m_shuttersNode
            };

            const char* names[] = {
                m_worldNode.name.c_str(),
                m_terrainNode.name.c_str(),
                m_castleNode.name.c_str(),
                m_bodyNode.name.c_str(),
                m_mastNode.name.c_str(),
                m_flagNode.name.c_str(),
                m_shuttersNode.name.c_str()
            };

            ImGui::Combo("Object", &m_selectedNode, names, 7);

            SceneNode& node = *nodes[m_selectedNode];

            ImGui::DragFloat3("Position", &node.position.x, 0.1f);
            ImGui::DragFloat3("Rotation (deg)", &node.rotation.x, 1.0f);

            ImGui::DragFloat3(
                "Scale", &node.scale.x, 0.01f,
                0.01f, 10.0f, "%.2f",
                ImGuiSliderFlags_AlwaysClamp);

            const glm::vec3 globalPosition =
                glm::vec3(node.worldMatrix()[3]);

            ImGui::Text(
                "Parent: %s",
                node.parent ? node.parent->name.c_str() : "none");

            ImGui::Text(
                "Local: %.2f, %.2f, %.2f",
                node.position.x, node.position.y, node.position.z);

            ImGui::Text(
                "Global: %.2f, %.2f, %.2f",
                globalPosition.x, globalPosition.y, globalPosition.z);

            ImGui::Text("Seed: %u", m_generator.seed());
            ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
            ImGui::Text("sRGB: framebuffer");

            ImGui::SeparatorText("Animation");

            ImGui::Checkbox("Pause animation", &m_animationPaused);

            ImGui::SliderFloat(
                "Animation speed", &m_animationSpeed,
                0.1f, 3.0f, "%.1fx",
                ImGuiSliderFlags_AlwaysClamp);

            ImGui::Text(
                "Flag Y (total): %.1f deg",
                m_flagNode.rotation.y + m_flagNode.animationRotationY);

            ImGui::SeparatorText("Terrain");

            terrainChanged |= ImGui::SliderFloat(
                "Amplitude", &m_params.amplitude, 0.5f, 20.0f);

            terrainChanged |= ImGui::SliderFloat(
                "Frequency", &m_params.baseFrequency, 0.01f, 0.5f);

            terrainChanged |= ImGui::SliderFloat(
                "Freq gain", &m_params.frequencyGain, 1.1f, 3.0f);

            terrainChanged |= ImGui::SliderFloat(
                "Persistence", &m_params.amplitudePersistence,
                0.1f, 0.9f);

            terrainChanged |= ImGui::SliderInt(
                "Octaves", &m_params.octaves,
                1, 8, "%d",
                ImGuiSliderFlags_AlwaysClamp);

            terrainChanged |= ImGui::SliderInt(
                "Grid size", &m_params.gridSize,
                64, 256, "%d",
                ImGuiSliderFlags_AlwaysClamp);

            terrainChanged |= ImGui::SliderFloat(
                "World size", &m_params.worldSize, 20.0f, 300.0f);

            ImGui::Text(
                "Mesh: %d vertices, %d triangles, %d indices",
                m_terrain.vertexCount(),
                m_terrain.triangleCount(),
                m_terrain.indexCount());

            ImGui::Checkbox("Wireframe", &m_wireframe);
            ImGui::SameLine();

            if (ImGui::Button("Reset params"))
            {
                m_params = TerrainParams{};
                terrainChanged = true;
            }

            ImGui::SeparatorText("Camera");

            float speed = m_camera.speed();

            if (ImGui::SliderFloat("Camera speed", &speed, 1.0f, 80.0f))
            {
                m_camera.setSpeed(speed);
            }

            float fov = m_camera.fov();

            if (ImGui::SliderFloat(
                "FOV", &fov, 20.0f, 100.0f, "%.1f",
                ImGuiSliderFlags_AlwaysClamp))
            {
                m_camera.setFov(fov);
            }

            if (ImGui::Button("Reset camera"))
            {
                m_camera.reset();
            }

            ImGui::TextWrapped(
                "Click window to capture mouse. Esc to release. "
                "WASD move, Space/Ctrl up/down.");

            ImGui::SeparatorText("Material");

            ImGui::ColorEdit3("Base color (linear)", &m_baseColor.x);

            ImGui::SliderFloat(
                "Shininess", &m_shininess,
                1.0f, 128.0f, "%.1f",
                ImGuiSliderFlags_AlwaysClamp);

            ImGui::SeparatorText("Directional light");

            ImGui::Checkbox(
                "Enable directional light", &m_directionalEnabled);

            ImGui::ColorEdit3(
                "Light color (linear)", &m_directionalColor.x);

            if (ImGui::DragFloat3(
                "Light direction", &m_directionalDirection.x, 0.05f))
            {
                if (glm::dot(
                    m_directionalDirection,
                    m_directionalDirection) < 0.000001f)
                {
                    m_directionalDirection =
                        glm::vec3(0.0f, -1.0f, 0.0f);
                }
            }

            ImGui::SeparatorText("Point light");

            ImGui::Checkbox("Enable point light", &m_pointEnabled);

            ImGui::DragFloat3(
                "Point position", &m_pointPosition.x, 0.1f);

            ImGui::ColorEdit3(
                "Point color (linear)", &m_pointColor.x);

            ImGui::SliderFloat(
                "Point intensity", &m_pointIntensity,
                0.0f, 10.0f, "%.1f",
                ImGuiSliderFlags_AlwaysClamp);

            ImGui::SeparatorText("Spot light");

            ImGui::Checkbox("Enable spot light", &m_spotEnabled);

            ImGui::DragFloat3(
                "Spot position", &m_spotPosition.x, 0.1f);

            if (ImGui::DragFloat3(
                "Spot direction", &m_spotDirection.x, 0.05f))
            {
                if (glm::dot(
                    m_spotDirection,
                    m_spotDirection) < 0.000001f)
                {
                    m_spotDirection =
                        glm::vec3(0.0f, -1.0f, 0.0f);
                }
            }

            ImGui::ColorEdit3(
                "Spot color (linear)", &m_spotColor.x);

            ImGui::SliderFloat(
                "Spot intensity", &m_spotIntensity,
                0.0f, 10.0f, "%.1f",
                ImGuiSliderFlags_AlwaysClamp);

            ImGui::SliderFloat(
                "Spot inner angle", &m_spotInnerAngle,
                1.0f, m_spotOuterAngle - 1.0f, "%.1f deg",
                ImGuiSliderFlags_AlwaysClamp);

            ImGui::SliderFloat(
                "Spot outer angle", &m_spotOuterAngle,
                m_spotInnerAngle + 1.0f, 80.0f, "%.1f deg",
                ImGuiSliderFlags_AlwaysClamp);

            ImGui::Checkbox("Show light markers", &m_showLightMarkers);

            ImGui::SeparatorText("Shadow map");

            ImGui::SliderFloat(
                "Shadow bias", &m_shadowBias,
                0.0f, 0.005f, "%.5f",
                ImGuiSliderFlags_AlwaysClamp);

            const char* resolutionNames[] = {
                "1024", "2048", "4096"
            };

            const int resolutions[] = {
                1024, 2048, 4096
            };

            if (ImGui::Combo(
                "Shadow resolution",
                &m_shadowResolutionIndex,
                resolutionNames,
                3))
            {
                m_shadowMap.resize(
                    resolutions[m_shadowResolutionIndex]);
            }

            if (m_directionalEnabled)
            {
                ImGui::Image(
                    static_cast<ImTextureID>(m_shadowMap.texture()),
                    ImVec2(256.0f, 256.0f),
                    ImVec2(0.0f, 1.0f),
                    ImVec2(1.0f, 0.0f));
            }
            else
            {
                ImGui::Text("Directional light is disabled.");
            }

            ImGui::SeparatorText("Rock instances");

            ImGui::SliderInt(
                "Instance count", &m_instanceCount,
                1, m_maxInstances, "%d",
                ImGuiSliderFlags_AlwaysClamp);

            if (ImGui::Button("1000"))
                m_instanceCount = 1000;

            ImGui::SameLine();

            if (ImGui::Button("10000"))
                m_instanceCount = 10000;

            ImGui::SameLine();

            if (ImGui::Button("100000"))
                m_instanceCount = 100000;
        }

        ImGui::End();

        m_terrainNeedsUpdate |= terrainChanged;

        if (m_terrainNeedsUpdate && !ImGui::IsAnyItemActive())
        {
            m_terrain.regenerate(m_generator, m_params);
            generateRockInstances();

            m_terrainNeedsUpdate = false;
        }
    }
}