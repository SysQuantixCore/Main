//======================================================================
// gfx/GfxBuffer.cpp
//======================================================================
#include "stdafx.h"
#include "gfx/GfxBuffer.h"
#include "gfx/GfxRawGL.h"
#include "gfx/GfxTrace.h"

#include <cstring>

namespace gfx
{
    namespace
    {
        size_t VertexStrideBytes(size_t strideFloats)
        {
            return strideFloats * sizeof(float);
        }
    }

    GfxBuffer::~GfxBuffer()
    {
        Release();
    }

    bool GfxBuffer::Create(size_t initialVertexCapacity)
    {
        Release();

        if (initialVertexCapacity == 0)
        {
            initialVertexCapacity = 1024;
        }

        m_StrideFloats = m_Bindless ? VERTEX_FLOATS_BINDLESS : VERTEX_FLOATS;
        const size_t strideBytes = VertexStrideBytes(m_StrideFloats);

        glGenVertexArrays(1, &m_Vao);
        glGenBuffers(1, &m_Vbo);
        if (m_Vao == 0 || m_Vbo == 0)
        {
            Release();
            return false;
        }

        glBindVertexArray(m_Vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_Vbo);

        if (m_Mapped)
        {
            // Persistently mapped exige ARB_buffer_storage (GL 4.4+).
            // Se o driver so tem 3.3, a extensao pode estar ausente: nesse
            // caso caimos para o caminho classico glBufferData/SubData.
            const bool hasStorage = (GLEW_ARB_buffer_storage != 0) &&
                                    (glBufferStorage != nullptr);
            if (hasStorage)
            {
                // Mapa COHERENT: a escrita fica visivel ao GPU sem
                // glFlushMappedBufferRange. O driver Intel rejeita esse flush
                // em maps PERSISTENT (GL_INVALID_OPERATION), por isso nao
                // chamamos. A sincronizacao e feita pelos fences do ring.
                const GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT |
                                         GL_MAP_COHERENT_BIT;
                glBufferStorage(GL_ARRAY_BUFFER,
                                static_cast<GLsizeiptr>(initialVertexCapacity * strideBytes),
                                nullptr, flags);
                m_MappedPtr = static_cast<float*>(
                    glMapBufferRange(GL_ARRAY_BUFFER, 0,
                                     static_cast<GLsizeiptr>(initialVertexCapacity * strideBytes),
                                     flags));
                if (m_MappedPtr == nullptr)
                {
                    m_Mapped = false;
                }
            }
            else
            {
                m_Mapped = false;   // sem extensao -> caminho classico
            }

            if (!m_Mapped)
            {
                glBufferData(GL_ARRAY_BUFFER,
                             static_cast<GLsizeiptr>(initialVertexCapacity * strideBytes),
                             nullptr, GL_DYNAMIC_DRAW);
            }
        }
        else
        {
            glBufferData(GL_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(initialVertexCapacity * strideBytes),
                         nullptr, GL_DYNAMIC_DRAW);
        }

        m_MappedWrite = 0;

        const GLsizei stride = static_cast<GLsizei>(strideBytes);

        glEnableVertexAttribArray(ATTRIB_POSITION);
        glVertexAttribPointer(ATTRIB_POSITION, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(sizeof(float) * VERTEX_POS_OFFSET));

        glEnableVertexAttribArray(ATTRIB_TEXCOORD);
        glVertexAttribPointer(ATTRIB_TEXCOORD, 2, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(sizeof(float) * VERTEX_TEXCOORD_OFFSET));

        glEnableVertexAttribArray(ATTRIB_COLOR);
        glVertexAttribPointer(ATTRIB_COLOR, 4, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(sizeof(float) * VERTEX_COLOR_OFFSET));

        if (m_Bindless)
        {
            // Handle GLuint64 como 2 uints (bits preservados pelo memcpy no renderer).
            glEnableVertexAttribArray(ATTRIB_TEXHANDLE);
            glVertexAttribIPointer(ATTRIB_TEXHANDLE, 2, GL_UNSIGNED_INT, stride,
                                   reinterpret_cast<const void*>(sizeof(float) * VERTEX_HANDLE_OFFSET));

            // Estado por vertice: evita flush do lote em glEnable/glDisable/
            // glAlphaFunc/glTexEnv/glFog.
            glEnableVertexAttribArray(ATTRIB_TEXSTATE);
            glVertexAttribIPointer(ATTRIB_TEXSTATE, 4, GL_INT, stride,
                                   reinterpret_cast<const void*>(sizeof(float) * VERTEX_STATE_OFFSET));
            glEnableVertexAttribArray(ATTRIB_ALPHAREF);
            glVertexAttribPointer(ATTRIB_ALPHAREF, 1, GL_FLOAT, GL_FALSE, stride,
                                  reinterpret_cast<const void*>(sizeof(float) * VERTEX_ALPHAREF_OFFSET));
        }

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);

        m_CapacityVertices = initialVertexCapacity;
        // 4 regioes independentes (uma por frame): a GPU fica no maximo 3
        // frames atras, entao nunca reescrevemos uma regiao em uso.
        m_RegionSize = m_Mapped ? (m_CapacityVertices / 4) : 0;
        m_RegionStart = 0;
        m_RegionIndex = 0;
        m_RegionHasData = false;
        return true;
    }

    void GfxBuffer::Release()
    {
        if (m_MappedPtr != nullptr)
        {
            glBindBuffer(GL_ARRAY_BUFFER, m_Vbo);
            glUnmapBuffer(GL_ARRAY_BUFFER);
            m_MappedPtr = nullptr;
        }
        if (m_Vbo != 0)
        {
            glDeleteBuffers(1, &m_Vbo);
            m_Vbo = 0;
        }
        if (m_Vao != 0)
        {
            glDeleteVertexArrays(1, &m_Vao);
            m_Vao = 0;
        }
        for (int i = 0; i < 4; ++i)
        {
            if (m_RegionFences[i] != nullptr)
            {
                glDeleteSync(m_RegionFences[i]);
                m_RegionFences[i] = nullptr;
            }
        }
        m_MappedWrite = 0;
        m_CapacityVertices = 0;
    }

    size_t GfxBuffer::Upload(const float* vertices, size_t vertexCount)
    {
        if (m_Vbo == 0 || vertices == nullptr || vertexCount == 0)
        {
            return static_cast<size_t>(-1);
        }

        const size_t requiredBytes = vertexCount * VertexStrideBytes(m_StrideFloats);

        if (m_Mapped && m_MappedPtr != nullptr)
        {
            // Uma primitiva nunca pode ocupar mais que uma regiao inteira.
            if (vertexCount > m_RegionSize)
            {
                static bool warned = false;
                if (!warned)
                {
                    warned = true;
                    Trace("[gfx] mapped: primitiva com %u vertices excede a regiao (%u); usa caminho classico.\r\n",
                          (unsigned)vertexCount, (unsigned)m_RegionSize);
                }
                return static_cast<size_t>(-1);
            }

            // NUNCA voltamos ao inicio da mesma regiao no meio do frame:
            // isso sobrescreveria vertices que os draws anteriores deste frame
            // ainda estao lendo (era a causa da imagem corrompida no Intel).
            // Em vez disso, sinalizamos a regiao atual e avancamos no ring.
            if (m_MappedWrite + vertexCount > m_RegionStart + m_RegionSize)
            {
                RotateRegion();
            }

            const size_t offsetFloats = m_MappedWrite * m_StrideFloats;
            float* dst = m_MappedPtr + offsetFloats;
            memcpy(dst, vertices, requiredBytes);
            // Mapa COHERENT: sem flush explicito (o Intel rejeita o flush).
            const size_t first = m_MappedWrite;
            m_MappedWrite += vertexCount;
            m_RegionHasData = true;
            return first;
        }

        // Caminho classico (glBufferSubData).
        glBindBuffer(GL_ARRAY_BUFFER, m_Vbo);

        if (vertexCount > m_CapacityVertices)
        {
            // Cresce em potencias de dois para evitar realocacoes frequentes.
            size_t newCapacity = (m_CapacityVertices > 0) ? m_CapacityVertices : 1024;
            while (newCapacity < vertexCount)
            {
                newCapacity *= 2;
            }
            glBufferData(GL_ARRAY_BUFFER,
                         static_cast<GLsizeiptr>(newCapacity * VertexStrideBytes(m_StrideFloats)),
                         nullptr,
                         GL_DYNAMIC_DRAW);
            m_CapacityVertices = newCapacity;
        }

        glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(requiredBytes), vertices);
        // O binding de GL_ARRAY_BUFFER e deixado como esta: o VAO guarda os
        // ponteiros dos atributos e desfazer o binding a cada draw custa uma
        // chamada de driver por primitiva.
        return 0;  // caminho classico: vertices sempre em offset 0
    }

    void GfxBuffer::Draw(GLenum mode, GLint first, GLsizei count)
    {
        if (m_Vao == 0 || count <= 0)
        {
            return;
        }

        // Mantem o VAO vinculado entre draws. Fazer bind/unbind a cada
        // primitiva custava 2 chamadas de driver por draw (centenas/frame).
        if (!m_VaoBound)
        {
            glBindVertexArray(m_Vao);
            m_VaoBound = true;
        }

        // IMPORTANTE: usar a funcao CRUA (gfx::raw::fnDrawArrays) e nao
        // glDrawArrays. A macro de redirecionamento do GfxGLAdapter.h
        // transforma "glDrawArrays" em "gfxGLDrawArrays", que voltaria para
        // gfx::Renderer::DrawArrays -> BuildFromClientArrays -> EmitPrimitive
        // -> GfxBuffer::Draw -> ... RECURSAO INFINITA (stack overflow).
        gfx::raw::fnDrawArrays(mode, first, count);
    }

    void GfxBuffer::DrawClient(GLenum mode, const float* vertices, GLsizei count)
    {
        if (vertices == nullptr || count <= 0)
        {
            return;
        }

        // Client arrays: os atributos apontam DIRETO para o array CPU. Sem VBO,
        // sem glBufferSubData - o driver copia internamente no glDrawArrays
        // (mesmo caminho que o fixed-function usava, mas com nosso shader).
        if (m_VaoBound)
        {
            glBindVertexArray(0);
            m_VaoBound = false;
        }
        glBindBuffer(GL_ARRAY_BUFFER, 0);  // client arrays exigem binding 0

        const GLsizei stride = static_cast<GLsizei>(VertexStrideBytes(m_StrideFloats));
        glEnableVertexAttribArray(ATTRIB_POSITION);
        glEnableVertexAttribArray(ATTRIB_TEXCOORD);
        glEnableVertexAttribArray(ATTRIB_COLOR);
        glVertexAttribPointer(ATTRIB_POSITION, 3, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(vertices + VERTEX_POS_OFFSET));
        glVertexAttribPointer(ATTRIB_TEXCOORD, 2, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(vertices + VERTEX_TEXCOORD_OFFSET));
        glVertexAttribPointer(ATTRIB_COLOR, 4, GL_FLOAT, GL_FALSE, stride,
                              reinterpret_cast<const void*>(vertices + VERTEX_COLOR_OFFSET));
        if (m_Bindless)
        {
            glEnableVertexAttribArray(ATTRIB_TEXHANDLE);
            glVertexAttribIPointer(ATTRIB_TEXHANDLE, 2, GL_UNSIGNED_INT, stride,
                                   reinterpret_cast<const void*>(vertices + VERTEX_HANDLE_OFFSET));
            glEnableVertexAttribArray(ATTRIB_TEXSTATE);
            glVertexAttribIPointer(ATTRIB_TEXSTATE, 4, GL_INT, stride,
                                   reinterpret_cast<const void*>(vertices + VERTEX_STATE_OFFSET));
            glEnableVertexAttribArray(ATTRIB_ALPHAREF);
            glVertexAttribPointer(ATTRIB_ALPHAREF, 1, GL_FLOAT, GL_FALSE, stride,
                                  reinterpret_cast<const void*>(vertices + VERTEX_ALPHAREF_OFFSET));
        }

        gfx::raw::fnDrawArrays(mode, 0, count);
    }

    void GfxBuffer::RotateRegion()
    {
        if (!m_Mapped || m_MappedPtr == nullptr || m_RegionSize == 0)
        {
            return;
        }

        // Sinaliza que a GPU terminou de LER a regiao que acabou de ser usada.
        if (m_RegionHasData && m_RegionFences[m_RegionIndex] == nullptr)
        {
            m_RegionFences[m_RegionIndex] =
                glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        }

        // Avanca no ring e espera o fence da proxima regiao. Espera bloqueante:
        // timeout 0 so verifica e nao garante que a GPU terminou de ler.
        m_RegionIndex = (m_RegionIndex + 1) % 4;
        GLsync& sync = m_RegionFences[m_RegionIndex];
        if (sync != nullptr)
        {
            glClientWaitSync(sync, GL_SYNC_FLUSH_COMMANDS_BIT, 1000000000ULL);
            glDeleteSync(sync);
            sync = nullptr;
        }

        m_RegionStart = static_cast<size_t>(m_RegionIndex) * m_RegionSize;
        m_MappedWrite = m_RegionStart;
        m_RegionHasData = false;
    }

    void GfxBuffer::BeginFrame()
    {
        RotateRegion();
    }

    void GfxBuffer::Unbind()
    {
        if (m_VaoBound)
        {
            glBindVertexArray(0);
            m_VaoBound = false;
        }
    }

    void GfxBuffer::Bind() const
    {
        if (m_Vao != 0)
        {
            glBindVertexArray(m_Vao);
        }
    }
}
