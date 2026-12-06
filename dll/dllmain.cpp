#include <Windows.h>
#include <d3d11.h>
#include <string>
#include <vector>
#include <cmath>
#include <cstdlib>

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

// Forward declarations for D3D
static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

enum AppState { LOGIN, INJECT, EXECUTOR };
AppState currentState = LOGIN;

char userBuf[64] = "";
char passBuf[64] = "";
bool loginError = false;
bool animating = false;
float animTimer = 0.0f;
std::string status = "Ready";
char scriptBuffer[1024 * 64] = "print(\"Dexa internal\")";

struct Star { float x, y, vx, vy, size; };
std::vector<Star> stars;

// ============================================================
// EXECUTION ENTRY POINT
// Fill this with the current Roblox Lua VM call once you have
// the internal offsets / function addresses for your version.
// ============================================================
void ExecuteLua(const std::string& script) {
    // Example pattern (offsets change every update):
    // uintptr_t scriptContext = ...;
    // lua_State* L = ...;
    // luaL_loadbuffer(L, script.c_str(), script.size(), "Dexa");
    // lua_pcall(L, 0, 0, 0);

    status = "Script received (" + std::to_string(script.size()) + " bytes) - fill ExecuteLua()";
    // TODO: Implement real execution here
}

void InitStars(float w, float h) {
    stars.clear();
    for (int i = 0; i < 150; i++) {
        Star s;
        s.x = (float)(rand() % (int)w);
        s.y = (float)(rand() % (int)h);
        s.vx = ((rand() % 300) - 150) / 40.0f;
        s.vy = ((rand() % 300) - 150) / 40.0f;
        s.size = 1.2f + (rand() % 40) / 15.0f;
        stars.push_back(s);
    }
}

void UpdateStars(float w, float h, float dt) {
    for (auto& s : stars) {
        s.x += s.vx * dt * 80.0f;
        s.y += s.vy * dt * 80.0f;
        if (s.x < 0) s.x = w; if (s.x > w) s.x = 0;
        if (s.y < 0) s.y = h; if (s.y > h) s.y = 0;
    }
}

void DrawStars(ImDrawList* dl, ImVec2 pos) {
    for (const auto& s : stars)
        dl->AddCircleFilled(ImVec2(pos.x + s.x, pos.y + s.y), s.size, IM_COL32(255, 255, 255, 200));
}

DWORD WINAPI UIThread(LPVOID) {
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"DexaInternal", nullptr };
    RegisterClassExW(&wc);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"Dexa", WS_OVERLAPPEDWINDOW, 100, 100, 1100, 700, nullptr, nullptr, wc.hInstance, nullptr);

    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }

    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.0f, 0.0f, 0.0f, 1.0f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.12f, 0.12f, 0.12f, 1.0f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.22f, 0.22f, 0.22f, 1.0f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.06f, 0.06f, 0.06f, 1.0f);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    bool done = false;
    while (!done) {
        MSG msg;
        while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGui::Begin("##main", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);

        ImVec2 winPos = ImGui::GetWindowPos();
        ImVec2 winSize = ImGui::GetWindowSize();
        ImDrawList* dl = ImGui::GetWindowDrawList();

        if (animating) {
            animTimer += io.DeltaTime;
            if (stars.empty()) InitStars(winSize.x, winSize.y);
            UpdateStars(winSize.x, winSize.y, io.DeltaTime);
            DrawStars(dl, winPos);
            if (animTimer > 2.2f) {
                animating = false;
                currentState = EXECUTOR;
                status = "Injected - ready for scripts";
                animTimer = 0.0f;
            }
        }

        if (currentState == LOGIN) {
            ImGui::SetCursorPos(ImVec2(winSize.x * 0.5f - 150, winSize.y * 0.5f - 80));
            ImGui::BeginGroup();
            ImGui::Text("User");
            ImGui::SetNextItemWidth(300);
            ImGui::InputText("##user", userBuf, sizeof(userBuf));
            ImGui::Text("Password");
            ImGui::SetNextItemWidth(300);
            ImGui::InputText("##pass", passBuf, sizeof(passBuf), ImGuiInputTextFlags_Password);
            if (ImGui::Button("Login", ImVec2(300, 40))) {
                if (strcmp(userBuf, "Admin") == 0 && strcmp(passBuf, "Admin") == 0) {
                    currentState = INJECT;
                    loginError = false;
                } else {
                    loginError = true;
                }
            }
            if (loginError) ImGui::TextColored(ImVec4(1, 0.3f, 0.3f, 1), "Invalid");
            ImGui::EndGroup();
        }
        else if (currentState == INJECT && !animating) {
            ImGui::SetCursorPos(ImVec2(winSize.x * 0.5f - 100, winSize.y * 0.5f - 30));
            if (ImGui::Button("Inject...", ImVec2(200, 60))) {
                animating = true;
                animTimer = 0.0f;
                InitStars(winSize.x, winSize.y);
            }
        }
        else if (currentState == EXECUTOR) {
            ImGui::SetCursorPos(ImVec2(20, 20));
            ImGui::Text("Dexa Internal  |  %s", status.c_str());
            ImGui::SetCursorPos(ImVec2(20, 50));
            ImGui::InputTextMultiline("##script", scriptBuffer, sizeof(scriptBuffer), ImVec2(winSize.x - 40, winSize.y - 140));
            ImGui::SetCursorPos(ImVec2(20, winSize.y - 70));
            if (ImGui::Button("Execute", ImVec2(160, 40))) {
                ExecuteLua(scriptBuffer);
            }
            ImGui::SameLine();
            if (ImGui::Button("Clear", ImVec2(160, 40))) {
                memset(scriptBuffer, 0, sizeof(scriptBuffer));
            }
        }

        ImGui::End();

        ImGui::Render();
        const float clear[4] = { 0, 0, 0, 1 };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_pSwapChain->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        CreateThread(nullptr, 0, UIThread, nullptr, 0, nullptr);
    }
    return TRUE;
}

// D3D helpers (same as before)
bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    if (D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext) != S_OK)
        return false;
    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
    pBackBuffer->Release();
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            // resize handling if needed
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}
