#ifndef OPENGLGP_PROJECT_PROJECT_H
#define OPENGLGP_PROJECT_PROJECT_H

#include "framework/FrameContext.h"
#include "project/Camera.h"
#include "project/Terrain.h"
#include "project/TerrainGenerator.h"
#include "project/GLShaderProgram.h"
#include "project/GLTexture2D.h"
#include "project/Model.h"
#include "project/SceneNode.h"
#include "project/GLBuffer.h"
#include "project/GLVertexArray.h"
#include "project/GLShadowMap.h"
#include <random>
#include <vector>
#include <cstddef>
#include <array>
#include "project/GpuTimer.h"

namespace openglgp::project
{
    class Project
    {
    public:
        void update(const framework::FrameContext& frame);
        void render(const framework::FrameContext& frame);
        void drawGui();
        void finishGpuFrame()
        {
            m_gpuTimer.endFrame();
        }


    private:
        void renderShadowMap();
        void initializeRocks();
        void generateRockInstances();
        void drawRocks();
        void ensureInitialized();
        void setupCastleParts();
        void setLighting(const gl::GLShaderProgram& shader) const;
                void initializeLightMarkers();
                void drawLightMarkers() const;
                bool m_vsync = false;

                int m_framebufferWidth = 0;
                int m_framebufferHeight = 0;
                int m_drawCalls = 0;

                const char* m_glVendor = "";
                const char* m_glRenderer = "";
                const char* m_glVersion = "";
        bool m_initialized = false;
        static constexpr int m_historySize = 100;

        std::array<float, m_historySize> m_cpuTimes{};
        int m_cpuWriteIndex = 0;
        int m_cpuFrameCount = 0;
        float m_cpuSum = 0.0f;
       
        TerrainGenerator m_generator{ 245114u };
        TerrainParams m_params;
        Terrain m_terrain;

        Model m_castle;
        gl::GLShaderProgram m_modelShader;

        gl::GLShadowMap m_shadowMap;
        float m_shadowBias = 0.0005f;
        int m_shadowResolutionIndex = 1;
        gl::GLShaderProgram m_shadowShader;
        glm::mat4 m_lightSpaceMatrix{ 1.0f };

        SceneNode m_worldNode{ "World" };
        SceneNode m_terrainNode{ "Terrain" };
        SceneNode m_castleNode{ "Castle" };
        SceneNode m_bodyNode{ "Body" };
        SceneNode m_mastNode{ "Mast" };
        SceneNode m_flagNode{ "Flag" };
        SceneNode m_shuttersNode{ "Shutters" };

        int m_selectedNode = 2;

        Camera m_camera;
        gl::GLShaderProgram m_rockShader;
        gl::GLBuffer m_rockVbo;
        gl::GLBuffer m_rockEbo;
        gl::GLBuffer m_rockInstances;
        gl::GLVertexArray m_rockVao;

        static constexpr int m_maxInstances = 100000;
        int m_instanceCount = 1000;
        GLsizei m_rockIndexCount = 0;
        gl::GLShaderProgram m_shader;
        gl::GLTexture2D m_terrainTexture;
        gl::GLTexture2D m_rockTexture;
      
        gl::GLShaderProgram m_markerShader;
        gl::GLBuffer m_markerVbo;
        gl::GLVertexArray m_markerVao;

        gl::GpuTimer m_gpuTimer;
        bool m_terrainNeedsUpdate = false;

        bool m_showLightMarkers = true;

        bool m_wireframe = false;
        bool m_animationPaused = false;
        float m_animationTime = 0.0f;
        float m_animationSpeed = 1.0f;


        glm::vec3 m_baseColor{ 1.0f };
        float m_shininess = 32.0f;
        bool m_directionalEnabled = true;
        glm::vec3 m_directionalDirection{ -0.4f, -1.0f, -0.3f };
        glm::vec3 m_directionalColor{ 1.0f };
        bool m_pointEnabled = true;
        glm::vec3 m_pointPosition{ 5.0f, 8.0f, 5.0f };
        glm::vec3 m_pointColor{ 1.0f, 0.7f, 0.4f };
        float m_pointIntensity = 1.0f;
        bool m_spotEnabled = true;
        glm::vec3 m_spotPosition{ -5.0f, 12.0f, 5.0f };
        glm::vec3 m_spotDirection{ 0.3f, -1.0f, -0.3f };
        glm::vec3 m_spotColor{ 1.0f };
        float m_spotIntensity = 3.0f;
        float m_spotInnerAngle = 15.0f;
        float m_spotOuterAngle = 25.0f;
        struct alignas(16) FrameData
        {
            glm::mat4 view;
            glm::mat4 projection;
            glm::vec4 cameraPosition;
        };

        static_assert(sizeof(FrameData) == 144);

        gl::GLBuffer m_frameUbo;
    };

}

#endif