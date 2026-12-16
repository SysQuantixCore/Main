//======================================================================
// gfx/GfxDebugPanel.cpp
//======================================================================
#include "stdafx.h"
#include "gfx/GfxDebugPanel.h"
#include "gfx/GfxConfig.h"
#include "gfx/GfxContext.h"
#include "gfx/GfxRenderer.h"
#include "steady_clock.h"

#include "imgui.h"

namespace gfx
{
    namespace
    {
        bool g_Visible = false;
        bool g_GateChecked = false;
        bool g_GateAllowed = false;

        bool IsDevPanelAllowed()
        {
            if (g_GateChecked)
            {
                return g_GateAllowed;
            }
            g_GateChecked = true;

            HKEY key = nullptr;
            if (RegOpenKeyExA(HKEY_CURRENT_USER,
                "Software\\Webzen\\Mu2\\Config", 0, KEY_READ, &key) == ERROR_SUCCESS)
            {
                DWORD value = 0;
                DWORD size = sizeof(value);
                if (RegQueryValueExA(key, "GfxDevPanel", nullptr, nullptr,
                    reinterpret_cast<LPBYTE>(&value), &size) == ERROR_SUCCESS)
                {
                    g_GateAllowed = (value != 0);
                }
                RegCloseKey(key);
            }
            return g_GateAllowed;
        }

        std::string IniPath()
        {
            char module[MAX_PATH] = { 0 };
            if (GetModuleFileNameA(nullptr, module, sizeof(module)) != 0)
            {
                char* slash = strrchr(module, '\\');
                if (slash != nullptr)
                {
                    *(slash + 1) = '\0';
                    return std::string(module) + "Graphics.ini";
                }
            }
            return "Graphics.ini";
        }

        void WriteIniBool(const char* key, bool value)
        {
            WritePrivateProfileStringA("Graphics", key, value ? "1" : "0", IniPath().c_str());
        }

        void WriteIniVersion(const char* version)
        {
            WritePrivateProfileStringA("Graphics", "RequestedVersion", version, IniPath().c_str());
        }

        void AppendMetric(std::string& out, const char* name, const std::string& value)
        {
            out += name;
            out += ": ";
            out += value;
            out += "\n";
        }
    }

    bool DebugPanel::IsHotkeyEnabled()
    {
        return IsDevPanelAllowed();
    }

    bool DebugPanel::PollHotkey()
    {
        if (!IsDevPanelAllowed())
        {
            return false;
        }

        // The game consumes VK_F9 before ImGui receives WM_KEYDOWN; using the
        // Windows asynchronous key state with edge detection is more reliable.
        static bool lastDown = false;
        const bool down = (::GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (down && !lastDown)
        {
            g_Visible = !g_Visible;
        }
        lastDown = down;
        return g_Visible;
    }

    void DebugPanel::Draw()
    {
        const Config& cfg = Config::Instance();
        const ContextInfo& info = GfxContext::LastInfo();
        Renderer& renderer = Renderer::Instance();

        ImGui::Begin("GFX Debug (F9)", &g_Visible,
            ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);

        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "OpenGL / Renderer");
        ImGui::Text("Backend: %s", cfg.GetBackendName());
        ImGui::Text("Requested version: %s", cfg.GetVersionName());
        ImGui::Text("Context: %d.%d (%s)", info.Major, info.Minor,
            info.Version.empty() ? "-" : info.Version.c_str());
        ImGui::Text("GPU: %s", info.Renderer.empty() ? "-" : info.Renderer.c_str());
        ImGui::Text("Vendor: %s", info.Vendor.empty() ? "-" : info.Vendor.c_str());
        ImGui::Text("Modern: %s | Profile: %s",
            renderer.IsModern() ? "yes" : "no",
            cfg.GetCoreProfile() ? "core" : "compatibility");
        if (!info.FallbackReason.empty())
        {
            ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f),
                "Fallback: %s", info.FallbackReason.c_str());
        }

        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "Extensions");
        ImGui::Text("bindless=%d multi_draw=%d buffer_storage=%d instancing=%d",
            GLEW_ARB_bindless_texture ? 1 : 0,
            GLEW_ARB_multi_draw_indirect ? 1 : 0,
            GLEW_ARB_buffer_storage ? 1 : 0,
            GLEW_ARB_draw_instanced ? 1 : 0);
        ImGui::Text("Resident bindless handles: %zu", renderer.TextureHandleCount());

        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "Metrics");
        const unsigned long long prims = renderer.PrimitiveCount();
        const unsigned long long draws = renderer.GlDrawCount();
        ImGui::Text("Primitives: %llu | glDraw: %llu | ratio: %.2f",
            prims, draws, draws ? (float)prims / (float)draws : 0.0f);
        ImGui::Text("Work/frame: %.2f ms | limit: %d FPS",
            gsteady_clock->GetLastWorkMs(), gsteady_clock->GetLimitFps());
        ImGui::Text("Batch=%d Mapped=%d Bindless=%d ClientArray=%d",
            renderer.IsBatching() ? 1 : 0,
            renderer.GetBuffer().IsMapped() ? 1 : 0,
            renderer.IsBindless() ? 1 : 0,
            cfg.GetClientArray() ? 1 : 0);

        if (ImGui::CollapsingHeader("Flush reasons"))
        {
            for (const auto& entry : renderer.FlushReasons())
            {
                ImGui::Text("%s = %d", entry.first.c_str(), entry.second);
            }
        }

        ImGui::Separator();
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.3f, 1.0f), "Configure (applies on next boot)");
        const char* versions[] = { "3.3", "4.1", "4.5", "4.6" };
        for (const char* version : versions)
        {
            if (ImGui::Button(version, ImVec2(48, 0)))
            {
                WriteIniVersion(version);
            }
            ImGui::SameLine();
        }
        ImGui::NewLine();

        bool batch = cfg.GetBatch();
        bool mapped = cfg.GetMapped();
        bool bindless = cfg.GetBindless();
        bool clientArray = cfg.GetClientArray();
        if (ImGui::Checkbox("Batch", &batch)) { WriteIniBool("Batch", batch); }
        if (ImGui::Checkbox("Mapped", &mapped)) { WriteIniBool("Mapped", mapped); }
        if (ImGui::Checkbox("Bindless", &bindless)) { WriteIniBool("Bindless", bindless); }
        if (ImGui::Checkbox("ClientArray", &clientArray)) { WriteIniBool("ClientArray", clientArray); }
        ImGui::TextDisabled("Restart the client to apply.");

        ImGui::Separator();
        if (ImGui::Button("Copy diagnostics"))
        {
            std::string report;
            AppendMetric(report, "backend", cfg.GetBackendName());
            AppendMetric(report, "requested_version", cfg.GetVersionName());
            AppendMetric(report, "context", std::to_string(info.Major) + "." + std::to_string(info.Minor));
            AppendMetric(report, "gpu", info.Renderer);
            AppendMetric(report, "vendor", info.Vendor);
            AppendMetric(report, "ratio", std::to_string(draws ? (float)prims / (float)draws : 0.0f));
            AppendMetric(report, "work_ms", std::to_string(gsteady_clock->GetLastWorkMs()));
            AppendMetric(report, "fallback", info.FallbackReason.empty() ? "-" : info.FallbackReason);
            ImGui::SetClipboardText(report.c_str());
        }

        ImGui::End();
    }
}