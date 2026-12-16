//======================================================================
// gfx/GfxDebugPanel.h
//
// Painel de desenvolvimento (ImGui) com status do renderizador moderno.
// Aberto com F9 quando habilitado no registro:
//   HKCU\Software\Webzen\Mu2\Config\GfxDevPanel = 1
//======================================================================
#pragma once

namespace gfx
{
    class DebugPanel
    {
    public:
        // Chamado entre ImGuiBridge::NewFrame() e RenderDrawData().
        // Atualiza a visibilidade (F9) e devolve se o painel deve ser desenhado.
        static bool PollHotkey();
        static void Draw();
        // true quando o painel esta habilitado e consome F9 (evita que o
        // MuHelper/filtro de chat recebam a mesma tecla).
        static bool IsHotkeyEnabled();
    };
}
