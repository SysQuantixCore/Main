//======================================================================
// gfx/GfxShader.h
//
// Compilacao/link de programas GLSL + cache de locals de uniform.
//
// Uniforms expostos pelo shader do jogo (ver GfxShaders.h):
//   uProjection, uModelView  (mat4)
//   uTexture                  (sampler2D)
//   uUseTexture, uTexEnvMode, uUseAlphaTest, uAlphaFunc, uUseFog (int)
//   uAlphaRef, uFogStart, uFogEnd (float)
//   uFogColor                 (vec3)
//======================================================================
#pragma once

#include <string>
#include <unordered_map>

#include "gfx/GfxTypes.h"

namespace gfx
{
    class Shader
    {
    public:
        Shader() = default;
        ~Shader();

        Shader(const Shader&) = delete;
        Shader& operator=(const Shader&) = delete;

        // Compila e linka. Retorna false e preenche errorLog em caso de falha.
        bool Compile(const char* vertexSource, const char* fragmentSource, std::string& errorLog);

        void Release();

        GLuint GetProgram() const { return m_Program; }
        bool   IsValid()     const { return m_Program != 0; }

        void Use() const;

        // Invalida o cache de glUseProgram. Deve ser chamado quando outro
        // codigo (ImGui, ScaleForm) pode ter trocado o programa atual.
        void InvalidateProgramCache() const { m_LastUsedProgram = 0xFFFFFFFF; }

        // Localizacao de uniform (cache interno). Pode ser guardada pelo
        // renderer para evitar a busca por string em cada draw.
        GLint GetUniformLocation(const char* name) { return GetLocation(name); }

        // Uniformes (retorna -1 se a uniform nao existir / foi otimizada).
        void SetInt(const char* name, GLint value);
        void SetFloat(const char* name, GLfloat value);
        void SetVec3(const char* name, GLfloat x, GLfloat y, GLfloat z);
        void SetMat4(const char* name, const float* value);
        void SetHandle(const char* name, GLuint64 value);

        const std::string& GetLastError() const { return m_ErrorLog; }

    private:
        GLint GetLocation(const char* name);

        GLuint m_Program = 0;
        GLuint m_VertexShader = 0;
        GLuint m_FragmentShader = 0;

        // Cache do programa atual: glUseProgram e uma das chamadas mais caras
        // por draw. O renderer desenha centenas de primitivas por frame, todas
        // com o mesmo programa, entao evitamos a chamada redundante.
        mutable GLuint m_LastUsedProgram = 0;

        std::unordered_map<std::string, GLint> m_UniformCache;
        std::string m_ErrorLog;
    };
}
