#ifndef OPENGLGP_PROJECT_GPUTIMER_H
#define OPENGLGP_PROJECT_GPUTIMER_H

#include <glad/glad.h>

namespace openglgp::project::gl
{
    class GpuTimer
    {
    public:
        enum Pass
        {
            Frame,
            Shadow,
            Main,
            PassCount
        };

        GpuTimer() = default;

        ~GpuTimer()
        {
            for (int i = 0; i < m_slotCount; ++i)
            {
                if (m_queries[i][0])
                    glDeleteQueries(PassCount * 2, m_queries[i]);
            }
        }

        GpuTimer(const GpuTimer&) = delete;
        GpuTimer& operator=(const GpuTimer&) = delete;
        void resetHistory()
        {
            m_historyIndex = 0;
            m_sampleCount = 0;

            for (int pass = 0; pass < PassCount; ++pass)
            {
                m_sums[pass] = 0.0f;

                for (int i = 0; i < m_historySize; ++i)
                    m_history[pass][i] = 0.0f;
            }

            m_discardFrames =
                m_pendingFrames + (m_recording ? 1 : 0);
        }
        void initialize()
        {
            if (m_queries[0][0]) return;

            const char* labels[] = {
                "gpu.frame.begin",
                "gpu.frame.end",
                "gpu.shadow.begin",
                "gpu.shadow.end",
                "gpu.main.begin",
                "gpu.main.end"
            };

            for (int i = 0; i < m_slotCount; ++i)
            {
                glCreateQueries(
                    GL_TIMESTAMP, PassCount * 2, m_queries[i]);

                for (int j = 0; j < PassCount * 2; ++j)
                {
                    glObjectLabel(
                        GL_QUERY, m_queries[i][j], -1, labels[j]);
                }
            }
        }

        void beginFrame()
        {

            collectResults();

            m_recording = m_pendingFrames < m_slotCount;

            if (m_recording)
                begin(Frame);
        }

        void begin(Pass pass)
        {
            if (!m_recording) return;

            glQueryCounter(

                m_queries[m_writeSlot][pass * 2],
                GL_TIMESTAMP);
        }

        void end(Pass pass)
        {
            if (!m_recording) return;

            glQueryCounter(
                m_queries[m_writeSlot][pass * 2 + 1],
                GL_TIMESTAMP);
        }

        void endFrame()
        {
            if (!m_recording) return;

            end(Frame);

            m_writeSlot = (m_writeSlot + 1) % m_slotCount;
            ++m_pendingFrames;

            m_recording = false;
        }

        int samples() const
        {
            return m_sampleCount;
        }

        int offset() const
        {
            return m_sampleCount == m_historySize
                ? m_historyIndex : 0;
        }

        float average(Pass pass) const
        {
            if (m_sampleCount == 0) return 0.0f;

            return m_sums[pass] / m_sampleCount;
        }

        const float* history(Pass pass) const
        {
            return m_history[pass];
        }

    private:
        void collectResults()
        {
            while (m_pendingFrames > 0)
            {
                for (int i = 0; i < PassCount * 2; ++i)
                {
                    GLint available = GL_FALSE;

                    glGetQueryObjectiv(
                        m_queries[m_readSlot][i],
                        GL_QUERY_RESULT_AVAILABLE,
                        &available);

                    if (!available) return;
                }
                if (m_discardFrames > 0)
                {
                    --m_discardFrames;

                    m_readSlot = (m_readSlot + 1) % m_slotCount;
                    --m_pendingFrames;

                    continue;
                }
                GLuint64 timestamps[PassCount * 2]{};

                for (int i = 0; i < PassCount * 2; ++i)
                {
                    glGetQueryObjectui64v(
                        m_queries[m_readSlot][i],
                        GL_QUERY_RESULT,
                        &timestamps[i]);
                }

                for (int pass = 0; pass < PassCount; ++pass)
                {
                    const GLuint64 elapsed =
                        timestamps[pass * 2 + 1]
                        - timestamps[pass * 2];

                    const float milliseconds =
                        static_cast<float>(elapsed) * 0.000001f;

                    m_sums[pass] -=
                        m_history[pass][m_historyIndex];

                    m_history[pass][m_historyIndex] = milliseconds;

                    m_sums[pass] += milliseconds;
                }

                m_historyIndex =
                    (m_historyIndex + 1) % m_historySize;

                if (m_sampleCount < m_historySize)
                    ++m_sampleCount;

                m_readSlot = (m_readSlot + 1) % m_slotCount;
                --m_pendingFrames;
            }
        }

        static constexpr int m_slotCount = 4;
        static constexpr int m_historySize = 100;


        GLuint m_queries[m_slotCount][PassCount * 2]{};

        float m_history[PassCount][m_historySize]{};
        float m_sums[PassCount]{};

        int m_writeSlot = 0;
        int m_readSlot = 0;
        int m_pendingFrames = 0;

        int m_historyIndex = 0;
        int m_sampleCount = 0;

        int m_discardFrames = 0;


        bool m_recording = false;
    };
}

#endif