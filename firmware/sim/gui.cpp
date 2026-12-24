// The simulator window (Dear ImGui on Direct3D 11): the OLED at 4 x with the menu knob under it, every input and
// fault as a switch, the outputs, live charts and the alarms. The same SimHal and core firmware as the console view
// and the self-test (sim_main.cpp).
//
// Knob: mouse wheel over it turns it (down = clockwise), a click pushes it; the arrow keys and Enter / space work
// too while no text field has the keyboard. Using the knob drops the speed back to x1, as on the console.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <d3d11.h>

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "sim_hal.h"

#pragma comment(lib, "d3d11")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

// ---------------------------------------------------------------- Direct3D 11 (from the ImGui example)
ID3D11Device* gDevice = nullptr;
ID3D11DeviceContext* gContext = nullptr;
IDXGISwapChain* gSwapChain = nullptr;
ID3D11RenderTargetView* gTarget = nullptr;
UINT gResizeW = 0, gResizeH = 0;
bool gOccluded = false;

void createTarget() {
    ID3D11Texture2D* back = nullptr;
    gSwapChain->GetBuffer(0, IID_PPV_ARGS(&back));
    gDevice->CreateRenderTargetView(back, nullptr, &gTarget);
    back->Release();
}
void releaseTarget() {
    if (gTarget) gTarget->Release(), gTarget = nullptr;
}
bool createDevice(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL got;
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 2,
                                                D3D11_SDK_VERSION, &sd, &gSwapChain, &gDevice, &got, &gContext);
    if (res == DXGI_ERROR_UNSUPPORTED)   // no GPU: the WARP software renderer
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 2, D3D11_SDK_VERSION,
                                            &sd, &gSwapChain, &gDevice, &got, &gContext);
    if (res != S_OK) return false;
    createTarget();
    return true;
}
void releaseDevice() {
    releaseTarget();
    if (gSwapChain) gSwapChain->Release(), gSwapChain = nullptr;
    if (gContext) gContext->Release(), gContext = nullptr;
    if (gDevice) gDevice->Release(), gDevice = nullptr;
}

LRESULT WINAPI wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return true;
    switch (msg) {
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            gResizeW = LOWORD(lParam);
            gResizeH = HIWORD(lParam);
            return 0;
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU) return 0;   // no Alt menu
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ---------------------------------------------------------------- live charts
// a ring of samples, one every kChartEveryS of sim time: 2 h on screen
constexpr int kChartN = 720;
constexpr uint32_t kChartEveryMs = 10000;
struct Series {
    float v[kChartN] = {};
    int head = 0, n = 0;
    void push(float x) {
        v[head] = x;
        head = (head + 1) % kChartN;
        if (n < kChartN) ++n;
    }
    float last() const { return n ? v[(head + kChartN - 1) % kChartN] : 0.0f; }
};
struct Charts {
    Series water, level, duty, pump, gyreA, gyreB;
    uint32_t next = 0;
    void sample(const SimHal& h, const App& app) {
        if (h.ms < next) return;
        next = h.ms + kChartEveryMs;
        water.push(static_cast<float>(h.water));
        level.push(static_cast<float>(h.level));
        duty.push(app.ctl.readings().heatDuty);
        pump.push(static_cast<float>(h.rpm_[0]));
        gyreA.push(h.motor_[1] * 100.0f);
        gyreB.push(h.motor_[2] * 100.0f);
    }
};

void chart(const char* label, const Series& s, float lo, float hi, const char* fmt, float height = 54.0f) {
    char overlay[48];
    snprintf(overlay, sizeof overlay, fmt, s.last());
    // PlotLines reads from values_offset onwards, wrapping: the oldest sample first
    const int offset = s.n < kChartN ? 0 : s.head;
    ImGui::TextUnformatted(label);
    ImGui::PlotLines((std::string("##") + label).c_str(), s.v, s.n, offset, overlay, lo, hi,
                     ImVec2(ImGui::GetContentRegionAvail().x, height));
}

// ---------------------------------------------------------------- front panel
enum class Tint : int { White, Blue, Yellow };
ImU32 tintColour(Tint t) {
    switch (t) {
        case Tint::Blue: return IM_COL32(90, 175, 255, 255);
        case Tint::Yellow: return IM_COL32(255, 215, 70, 255);
        default: return IM_COL32(232, 240, 255, 255);
    }
}

// the OLED at `zoom` px per pixel, each pixel a square dot with a dark gap like the real panel
void drawOled(const SimHal& h, float zoom, Tint tint) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = kScreenW * zoom, ht = kScreenH * zoom, bezel = 10.0f;
    dl->AddRectFilled(ImVec2(p.x, p.y), ImVec2(p.x + w + 2 * bezel, p.y + ht + 2 * bezel), IM_COL32(18, 18, 20, 255), 6.0f);
    dl->AddRectFilled(ImVec2(p.x + bezel, p.y + bezel), ImVec2(p.x + bezel + w, p.y + bezel + ht), IM_COL32(4, 6, 8, 255));
    const ImU32 on = tintColour(tint);
    const float dot = zoom > 2.5f ? zoom - 1.0f : zoom;
    for (int y = 0; y < kScreenH; ++y)
        for (int x = 0; x < kScreenW; ++x)
            if (h.px(x, y)) {
                const float x0 = p.x + bezel + x * zoom, y0 = p.y + bezel + y * zoom;
                dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + dot, y0 + dot), on);
            }
    ImGui::Dummy(ImVec2(w + 2 * bezel, ht + 2 * bezel));
}

// the menu knob: wheel turns it, a click pushes it. Returns true when it was used.
bool drawKnob(SimHal& h, float& angle) {
    const float r = 42.0f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const ImVec2 c(p.x + r + 4, p.y + r + 4);
    ImGui::InvisibleButton("knob", ImVec2(2 * r + 8, 2 * r + 8));
    bool used = false;
    const bool hover = ImGui::IsItemHovered();
    if (hover) {
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel < 0) h.press(Knob::Cw), angle += 18.0f, used = true;
        if (wheel > 0) h.press(Knob::Ccw), angle -= 18.0f, used = true;
        ImGui::SetTooltip("Wheel: turn (down = clockwise)\nClick: push");
    }
    if (ImGui::IsItemClicked()) h.press(Knob::Push), used = true;
    const bool down = h.menuPressed();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddCircleFilled(c, r, down ? IM_COL32(55, 58, 64, 255) : IM_COL32(70, 74, 82, 255), 48);
    for (int k = 0; k < 20; ++k) {   // knurling, turning with the knob
        const float a = (angle + k * 18.0f) * 3.14159265f / 180.0f;
        dl->AddLine(ImVec2(c.x + std::cos(a) * (r - 6), c.y + std::sin(a) * (r - 6)),
                    ImVec2(c.x + std::cos(a) * r, c.y + std::sin(a) * r), IM_COL32(40, 42, 48, 255), 2.0f);
    }
    dl->AddCircle(c, r, hover ? IM_COL32(150, 200, 255, 255) : IM_COL32(110, 114, 122, 255), 48, 2.0f);
    const float a = (angle - 90.0f) * 3.14159265f / 180.0f;
    dl->AddLine(c, ImVec2(c.x + std::cos(a) * (r - 10), c.y + std::sin(a) * (r - 10)), IM_COL32(235, 235, 235, 255), 4.0f);
    dl->AddCircleFilled(c, down ? 9.0f : 7.0f, IM_COL32(30, 32, 36, 255));
    return used;
}

void lamp(bool on, const char* name, ImU32 colour = IM_COL32(80, 220, 110, 255)) {
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float s = ImGui::GetTextLineHeight();
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(p.x + s / 2, p.y + s / 2), s * 0.36f,
                                                on ? colour : IM_COL32(60, 62, 66, 255));
    ImGui::Dummy(ImVec2(s, s));
    ImGui::SameLine();
    ImGui::TextUnformatted(name);
}

void section(const char* title) {
    ImGui::Spacing();
    ImGui::SeparatorText(title);
}

}  // namespace

int runGui() {
    WNDCLASSEXW wc = {sizeof(wc), CS_CLASSDC, wndProc, 0, 0, GetModuleHandleW(nullptr), nullptr, nullptr, nullptr,
                      nullptr, L"ReefSim", nullptr};
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"PickleReef V2 simulator", WS_OVERLAPPEDWINDOW, 60, 40, 1500, 900,
                              nullptr, nullptr, wc.hInstance, nullptr);
    if (!createDevice(hwnd)) {
        releaseDevice();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        fprintf(stderr, "Direct3D 11 isn't available: run reefsim --console instead\n");
        return 1;
    }
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;   // the layout is fixed: nothing to remember
    ImGui::StyleColorsDark();
    ImGuiStyle& st = ImGui::GetStyle();
    st.WindowRounding = 0;
    st.FrameRounding = 4;
    st.ItemSpacing = ImVec2(8, 5);
    if (GetFileAttributesA("C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES)
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 17.0f);
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(gDevice, gContext);

    SimHal h;
    App app(h);
    app.begin();
    Charts charts;
    const int speeds[] = {1, 10, 60, 600};
    int si = 0;
    bool paused = false;
    float knobAngle = 0.0f;
    Tint tint = Tint::White;
    std::string lastShot;
    double owedMs = 0;   // sim time still to run this frame

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;
        if (gOccluded && gSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
            Sleep(10);
            continue;
        }
        gOccluded = false;
        if (gResizeW && gResizeH) {
            releaseTarget();
            gSwapChain->ResizeBuffers(0, gResizeW, gResizeH, DXGI_FORMAT_UNKNOWN, 0);
            gResizeW = gResizeH = 0;
            createTarget();
        }

        // run the sim for the real time since the last frame, at the chosen speed (at most 1 s of real time)
        if (!paused) {
            owedMs += std::min(io.DeltaTime, 1.0f) * 1000.0 * speeds[si];
            for (int n = 0; owedMs >= kTickMs && n < 5000; ++n) {
                h.step(app);
                charts.sample(h, app);
                owedMs -= kTickMs;
            }
            if (owedMs > 1000.0 * speeds[si]) owedMs = 0;   // fell behind: drop it rather than catch up
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        // keyboard knob, as on the console
        bool knobUsed = false;
        if (!io.WantTextInput) {
            if (ImGui::IsKeyPressed(ImGuiKey_DownArrow) || ImGui::IsKeyPressed(ImGuiKey_RightArrow))
                h.press(Knob::Cw), knobAngle += 18.0f, knobUsed = true;
            if (ImGui::IsKeyPressed(ImGuiKey_UpArrow) || ImGui::IsKeyPressed(ImGuiKey_LeftArrow))
                h.press(Knob::Ccw), knobAngle -= 18.0f, knobUsed = true;
            if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_Space, false))
                h.press(Knob::Push), knobUsed = true;
        }

        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->WorkPos);
        ImGui::SetNextWindowSize(vp->WorkSize);
        ImGui::Begin("main", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
                         ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNav);
        const float colGap = 10.0f, leftW = 560.0f, midW = 360.0f;

        // ---------------- left: the front panel
        ImGui::BeginChild("panel", ImVec2(leftW, 0), ImGuiChildFlags_Borders);
        {
            const uint32_t s = h.ms / 1000;
            ImGui::Text("Sim time  %ud %02u:%02u:%02u", s / 86400, s / 3600 % 24, s / 60 % 60, s % 60);
            ImGui::SameLine(leftW - 230);
            ImGui::Text("%s", app.ui.splashing() ? "starting up" : app.ui.inSettings() ? "settings" : app.ui.pageTitle());
            ImGui::Spacing();
            drawOled(h, 4.0f, tint);
            ImGui::Spacing();
            knobUsed |= drawKnob(h, knobAngle);
            ImGui::SameLine();
            ImGui::BeginGroup();
            if (ImGui::Button(" < ")) h.press(Knob::Ccw), knobAngle -= 18.0f, knobUsed = true;
            ImGui::SameLine();
            if (ImGui::Button(" Push ")) h.press(Knob::Push), knobUsed = true;
            ImGui::SameLine();
            if (ImGui::Button(" > ")) h.press(Knob::Cw), knobAngle += 18.0f, knobUsed = true;
            ImGui::TextDisabled("wheel / arrows turn, click / Enter pushes");
            const ImU32 led = IM_COL32(h.led_[0] ? 255 : 40, h.led_[1] ? 255 : 40, h.led_[2] ? 255 : 40, 255);
            lamp(true, "Status LED", led);
            ImGui::EndGroup();
            if (knobUsed) si = 0;

            // the mains box's six LEDs through the same front panel, left to right as seen from the front
            section("Mains front panel");
            {
                const char* names[] = {"MAINS", "12V", "HT1", "HT2", "SKM", "ACC"};
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 p0 = ImGui::GetCursorScreenPos();
                const float pitch = 64.0f, r = 9.0f;
                dl->AddRectFilled(p0, ImVec2(p0.x + pitch * 6 + 16, p0.y + 52), IM_COL32(22, 23, 26, 255), 4.0f);
                for (int i = 0; i < 6; ++i) {
                    const ImVec2 c(p0.x + 8 + pitch * (i + 0.5f), p0.y + 16);
                    const SimHal::Lamp l = h.panelLamp(i);
                    const ImU32 col = l == SimHal::Lamp::Red     ? IM_COL32(255, 60, 45, 255)
                                      : l == SimHal::Lamp::Green ? IM_COL32(70, 235, 90, 255)
                                                                 : IM_COL32(70, 72, 76, 255);
                    if (l != SimHal::Lamp::Off) dl->AddCircleFilled(c, r + 5, (col & 0x00FFFFFF) | 0x40000000);
                    dl->AddCircleFilled(c, r, col);
                    dl->AddCircle(c, r + 1, IM_COL32(120, 122, 128, 255), 0, 1.0f);
                    const ImVec2 ts = ImGui::CalcTextSize(names[i]);
                    dl->AddText(ImVec2(c.x - ts.x / 2, p0.y + 30), IM_COL32(200, 200, 205, 255), names[i]);
                }
                ImGui::Dummy(ImVec2(pitch * 6 + 16, 56));
                ImGui::TextUnformatted("Blow a fuse");
                const char* fuses[] = {"F1 live in", "F5 GP", "F4 skimmer", "F2 heater 1", "F3 heater 2"};
                for (int f = 0; f < SimHal::kFuses; ++f) {
                    ImGui::SameLine();
                    ImGui::Checkbox(fuses[f], &h.blown_[f]);
                }
                ImGui::Checkbox("Mains supply off (UPS carries the controller)", &h.mainsOff);
                ImGui::SameLine();
                ImGui::Checkbox("Mains link unplugged", &h.linkUnplugged);
                ImGui::Checkbox("Hub passes on the UPS state", &h.hubSendsUps);
                ImGui::SameLine();
                {
                    const Readings& rd = app.ctl.readings();
                    ImGui::TextDisabled("  controller sees: mains box %s, UPS %s", rd.mainsOk ? "powered" : "NO MAINS",
                                        rd.ups < 0 ? "unknown" : rd.ups ? "on battery" : "on mains");
                }
                ImGui::TextDisabled("green = on; red = that channel's fuse open (needs mains across it); MAINS red = no mains");
            }

            section("Simulation");
            ImGui::TextUnformatted("Speed");
            for (int i = 0; i < 4; ++i) {
                ImGui::SameLine();
                char b[8];
                snprintf(b, sizeof b, "x%d", speeds[i]);
                ImGui::RadioButton(b, &si, i);
            }
            ImGui::SameLine();
            ImGui::Checkbox("Pause", &paused);
            ImGui::TextUnformatted("OLED colour");
            ImGui::SameLine();
            int t = static_cast<int>(tint);
            ImGui::RadioButton("white", &t, 0);
            ImGui::SameLine();
            ImGui::RadioButton("blue", &t, 1);
            ImGui::SameLine();
            ImGui::RadioButton("yellow", &t, 2);
            tint = static_cast<Tint>(t);
            if (ImGui::Button("Save screenshot (PNG)")) lastShot = shot(h, "snapshot", false);
            if (!lastShot.empty()) {
                ImGui::SameLine();
                ImGui::TextDisabled("%s", lastShot.substr(lastShot.find_last_of('\\') + 1).c_str());
            }
            ImGui::TextDisabled("Settings and latched alarms persist in %s", kSettingsFile);
        }
        ImGui::EndChild();

        // ---------------- middle: the world the board sees (inputs and faults)
        ImGui::SameLine(0, colGap);
        ImGui::BeginChild("inputs", ImVec2(midW, 0), ImGuiChildFlags_Borders);
        {
            section("Tank");
            ImGui::Text("Water %.2f C", h.water);
            float air = static_cast<float>(h.air);
            ImGui::SetNextItemWidth(-90);
            if (ImGui::SliderFloat("Room air", &air, 10.0f, 32.0f, "%.1f C")) h.air = air;
            ImGui::Text("Sump %+.1f mm from the low float", h.level);
            ImGui::SameLine();
            if (ImGui::SmallButton("Evaporate 5 mm")) h.level -= 5.0;

            section("ATO and skimmer");
            ImGui::Checkbox("Low float stuck dry", &h.minStuckDry);
            ImGui::Checkbox("Max float stuck tripped", &h.maxStuckTripped);
            ImGui::Checkbox("RO/DI reservoir empty", &h.rodiEmpty);
            ImGui::Text("RO/DI %.1f L of %.0f", h.rodiL, SimHal::kRodiL);
            ImGui::SameLine();
            if (ImGui::SmallButton("Refill")) h.rodiL = SimHal::kRodiL;   // then "RO/DI refilled" in the menu
            ImGui::Checkbox("Skimmer overflow float high", &h.skimHigh);

            section("Roller");
            if (ImGui::Button("Clog the fleece now")) h.clog = std::max(h.clog, 1.0);
            ImGui::SameLine();
            if (ImGui::Button("Fit a new roll")) h.fleeceMm = SimHal::kRollMm;   // then "New roll" in the menu
            ImGui::Text("Supply roll %.0f mm across, %.2f m on it", h.rollDiameter(), h.fleeceMm / 1000.0);
            ImGui::Checkbox("Roll used up", &h.rollEmpty);
            ImGui::Checkbox("Roller motor jammed", &h.jammed);

            section("Heaters and probes");
            ImGui::Checkbox("Both elements dead", &h.deadHeaters);
            ImGui::Checkbox("Heater 1 SSR welded on", &h.welded);
            ImGui::Checkbox("Unplug heater 1 probe", &h.unplug_[0]);
            ImGui::Checkbox("Unplug heater 2 probe", &h.unplug_[1]);
            ImGui::Checkbox("Unplug ambient probe", &h.unplug_[2]);
            bool drift = h.probe2Off != 0.0;
            if (ImGui::Checkbox("Probe 2 reads 1 C high", &drift)) h.probe2Off = drift ? 1.0 : 0.0;

            section("Pumps and drives");
            ImGui::Checkbox("Return pump locked", &h.fault_[0]);
            ImGui::Checkbox("Gyre A locked", &h.fault_[1]);
            ImGui::Checkbox("Gyre B locked", &h.fault_[2]);
            ImGui::Checkbox("Drive 24 V fuse blown", &h.noSupply);
            ImGui::Checkbox("Return line blocked", &h.blocked);

            section("Board");
            ImGui::Checkbox("IO expander stops answering", &h.inputsLost);
            ImGui::Checkbox("ReefNet hub online", &h.hubUp);
            ImGui::TextDisabled("%u frames sent to the hub", h.framesSent);
        }
        ImGui::EndChild();

        // ---------------- right: outputs, charts, alarms
        ImGui::SameLine(0, colGap);
        ImGui::BeginChild("outputs", ImVec2(0, 0), ImGuiChildFlags_Borders);
        {
            section("Outputs");
            const struct {
                const char* name;
                Relay relay;
            } relays[] = {{"Heater master", Relay::HeatMaster}, {"Heater 1 SSR", Relay::Heat1},
                          {"Heater 2 SSR", Relay::Heat2},       {"Skimmer", Relay::Skimmer},
                          {"Outlet", Relay::Outlet},            {"ATO pump", Relay::AtoPump}};
            if (ImGui::BeginTable("relays", 3)) {
                for (const auto& rl : relays) {
                    ImGui::TableNextColumn();
                    lamp(h.relay_[idx(rl.relay)], rl.name,
                         rl.relay == Relay::Heat1 || rl.relay == Relay::Heat2 ? IM_COL32(255, 140, 60, 255)
                                                                              : IM_COL32(80, 220, 110, 255));
                }
                ImGui::EndTable();
            }
            if (ImGui::BeginTable("motors", 5, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                ImGui::TableSetupColumn("Motor");
                ImGui::TableSetupColumn("Speed");
                ImGui::TableSetupColumn("rpm");
                ImGui::TableSetupColumn("Volts");
                ImGui::TableSetupColumn("Watts");
                ImGui::TableHeadersRow();
                const char* names[] = {"Return pump", "Gyre A", "Gyre B"};
                for (int i = 0; i < 3; ++i) {
                    const DriveInfo d = h.drive(static_cast<Motor>(i));
                    ImGui::TableNextColumn();
                    ImGui::TextUnformatted(names[i]);
                    ImGui::TableNextColumn();
                    ImGui::ProgressBar(h.motor_[i], ImVec2(-1, 0));
                    ImGui::TableNextColumn();
                    ImGui::Text("%.0f", h.rpm_[i]);
                    ImGui::TableNextColumn();
                    ImGui::Text("%.1f", d.volts);
                    ImGui::TableNextColumn();
                    ImGui::Text("%.0f", d.volts * d.amps);
                }
                ImGui::EndTable();
            }
            ImGui::Text("Flow %.1f L/min", h.flow);

            // The roller runs in short bursts (about 0.8 s for 30 mm each time the fleece clogs, every ~20 sim
            // minutes), too quick to see as a speed at x60 and up: show the advances and the float instead, and keep
            // the lamp lit for a moment after each one.
            {
                static uint32_t seenAdv = 0, lastAdvMs = 0;
                static double litUntil = 0;
                const Readings& r = app.ctl.readings();
                if (r.rollerAdvances != seenAdv) {
                    seenAdv = r.rollerAdvances;
                    lastAdvMs = h.ms;
                    litUntil = ImGui::GetTime() + 0.6;
                }
                lamp(r.rollerRunning || ImGui::GetTime() < litUntil, "Roller", IM_COL32(80, 220, 110, 255));
                ImGui::SameLine();
                if (seenAdv) ImGui::Text("  %u advances, last %.0f min ago", static_cast<unsigned>(seenAdv), (h.ms - lastAdvMs) / 60000.0);
                else ImGui::TextUnformatted("  no advances yet");
                ImGui::SameLine();
                ImGui::TextDisabled("  encoder %.0f", h.encoder);
                // the float is a plain on/off input, as the controller sees it; the clog is only the sim's model
                lamp(h.sensor(Sensor::RollerFloat), "Roller float high", IM_COL32(255, 170, 60, 255));
                ImGui::SameLine();
                ImGui::TextDisabled("   sim: fleece %.0f %% clogged (the float trips at 100 %%)", std::min(h.clog, 1.0) * 100.0);
                // what the controller counts on the encoder: starts full on "New roll", down 30 mm an advance
                const float lenM = app.settings.rollLengthM;
                char fleeceText[48];
                if (lenM > 0) {
                    snprintf(fleeceText, sizeof fleeceText, "%.3f m of %.0f m left (%.1f %%)", app.ctl.rollLeftM(), lenM,
                             app.ctl.rollLeftM() / lenM * 100.0f);
                    ImGui::Text("Fleece left");
                    ImGui::SameLine();
                    ImGui::ProgressBar(app.ctl.rollLeftM() / lenM, ImVec2(-1, 0), fleeceText);
                } else {
                    ImGui::Text("Fleece used %.3f m (no roll length set)", app.settings.rollUsedMm / 1000.0);
                }
                ImGui::TextDisabled("Encoder count used %u mm; roll now %.0f mm across (estimated)",
                                    static_cast<unsigned>(app.settings.rollUsedMm), app.ctl.rollDiameterMm());
            }

            section("Last 2 hours");
            const float sp = app.settings.setpoint;
            chart("Water temperature", charts.water, sp - 1.5f, sp + 1.5f, "%.2f C");
            chart("Heater duty", charts.duty, 0.0f, 100.0f, "%.0f %%", 40.0f);
            chart("Sump level", charts.level, -10.0f, 15.0f, "%+.1f mm", 40.0f);
            chart("Return pump", charts.pump, 0.0f, 3200.0f, "%.0f rpm", 40.0f);
            chart("Gyre A", charts.gyreA, 0.0f, 100.0f, "%.0f %%", 40.0f);
            chart("Gyre B", charts.gyreB, 0.0f, 100.0f, "%.0f %%", 40.0f);

            section("Alarms");
            if (const uint32_t al = app.ctl.alarms()) {
                for (uint32_t bit = 1; bit; bit <<= 1)
                    if (al & bit)
                        ImGui::TextColored(ImVec4(1.0f, 0.42f, 0.38f, 1.0f), "%s  -  %s", alarmText(bit), app.ctl.alarmDetail(bit));
                if (ImGui::Button("Clear alarms")) app.ctl.clearAlarms();
            } else {
                ImGui::TextColored(ImVec4(0.4f, 0.85f, 0.5f, 1.0f), "none");
            }
            ImGui::TextDisabled("Home Assistant room heat: %s", app.ctl.readings().roomHeatNeeded ? "REQUESTED" : "not needed");
        }
        ImGui::EndChild();
        ImGui::End();

        ImGui::Render();
        const float clear[4] = {0.08f, 0.08f, 0.09f, 1.0f};
        gContext->OMSetRenderTargets(1, &gTarget, nullptr);
        gContext->ClearRenderTargetView(gTarget, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        gOccluded = gSwapChain->Present(1, 0) == DXGI_STATUS_OCCLUDED;   // vsync
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    releaseDevice();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}
