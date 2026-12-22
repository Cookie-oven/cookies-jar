// Cookie Overlay: Dear ImGui's DirectX 12 backend (imgui_impl_dx12.inl, the stock 1.91.9b file with its
// "#pragma comment(lib, d3dcompiler)" line removed) built with D3DCompile loaded at run time, so the mod needs no
// import library: d3dcompiler_47.dll ships with Windows 10 and 11.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <d3dcompiler.h>

typedef HRESULT(WINAPI* CookieD3DCompileFn)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**);

static HRESULT WINAPI CookieD3DCompile(LPCVOID src, SIZE_T size, LPCSTR name, const D3D_SHADER_MACRO* defines, ID3DInclude* include,
    LPCSTR entry, LPCSTR target, UINT flags1, UINT flags2, ID3DBlob** code, ID3DBlob** errors)
{
    static CookieD3DCompileFn fn;
    if (!fn)
    {
        HMODULE m = GetModuleHandleA("d3dcompiler_47.dll");
        if (!m) m = LoadLibraryA("d3dcompiler_47.dll");
        if (m) fn = (CookieD3DCompileFn)(void*)GetProcAddress(m, "D3DCompile");
    }
    return fn ? fn(src, size, name, defines, include, entry, target, flags1, flags2, code, errors) : E_FAIL;
}

#define D3DCompile CookieD3DCompile
#include "imgui_impl_dx12.inl"
