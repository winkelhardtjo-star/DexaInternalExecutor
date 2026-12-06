# Dexa Internal Executor

Injector EXE + internal DLL for Roblox.

## Structure
- `injector/injector.cpp` — finds RobloxPlayerBeta.exe and injects DexaDLL.dll
- `dll/dllmain.cpp` — UI (login Admin/Admin → star animation → script box) + ExecuteLua() stub

## Build (Visual Studio)

### Injector
1. New Empty Project (C++)
2. Add injector/injector.cpp
3. Set to Release x64
4. Build → Injector.exe

### DLL
1. New Dynamic Library (DLL) project
2. Add dll/dllmain.cpp
3. Add ImGui sources (imgui.cpp, imgui_draw.cpp, imgui_tables.cpp, imgui_widgets.cpp, backends/imgui_impl_win32.cpp, imgui_impl_dx11.cpp)
4. Include directories: ImGui folder + backends
5. Link: d3d11.lib dxgi.lib
6. Build → DexaDLL.dll

## Usage
1. Place Injector.exe and DexaDLL.dll in the same folder.
2. Start Roblox.
3. Run Injector.exe
4. Login with Admin / Admin
5. Click Inject...
6. Paste Lua and Execute

## Execution
The `ExecuteLua()` function in dllmain.cpp is the place to put the real call once you have the current internal offsets for the Lua state / ScriptContext on your Roblox version.
