/* Cookie Overlay (cookie.overlay) 1.0.0-cookie.2: draws other mods' shapes and text over the game (DirectX 12).
 *
 * How: the game's swap chain Present / Present1 / ResizeBuffers / ResizeBuffers1 and the command queue's
 * ExecuteCommandLists are hooked through HellForge's hook chain (the F8 editor, RTSS and ShadowPlay hook the same
 * functions; the chain keeps everyone's hook). The function addresses come from a throwaway device, queue and swap
 * chain made once the game is drawing (1.1.1, WaitToHook), at priority 100 so the overlay runs ahead of the F8 editor in each chain. When a mod has a layer to show, each Present records one command list on the game's
 * own direct queue (the one the presenting thread last used): back buffer PRESENT -> RENDER_TARGET, Dear ImGui's
 * draw lists, -> PRESENT. With nothing to show it does no work at all.
 *
 * Safety: draw-only (no input, no window hooks, no files). Any failure (a D3D call, an ImGui check) switches drawing off
 * for the session, with the reason in the log and the mod's status; the hooks then only pass through. A GPU more than
 * a second behind only skips frames until it has caught up (cookie.5). Other mods find the API with GetModuleHandleA("cookie_overlay.dll") + GetProcAddress("cookie_overlay_api").
 *
 * 1.1.0 (11-28), screenshots: capture(tag) (API version 2) takes the next frame the game presents, as the game drew it
 * (its HUD in, our layers out): at that Present one more command list copies the back buffer into a readback buffer on
 * the game's queue; when the GPU is past it, a thread of ours converts it and writes shot-NNN-<tag>.jpg (Windows' own
 * JPEG encoder, WIC) into the session's logs folder. One shot in flight at a time, CAP_MAX a session. With no shot asked
 * for, nothing changes: no work in the frame. Made so a mod (Dual-Wield first) can see what the player sees. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wincodec.h>
#include <atomic>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <float.h>
#include "hellforge_mod.h"
#include "cookie_overlay.h"
#include "imgui/imgui.h"
#include "imgui/imgui_impl_dx12.h"

#define VERSION "1.1.1"
#define HOOK_PRIORITY 100   /* ahead of the F8 editor (priority 0) in each shared chain */
#define STALL_SECONDS 3.0f
#define SLOTS 3          /* ImGui frames in flight: one command allocator and fence value each */
#define MAX_LAYERS 16
#define MAX_BUFFERS 8
#define FONT_PIXELS 48.0f

static const HfApi* hf;
static HfMod* g_mod;
static std::atomic<int> g_off{0};      /* 1: drawing off for good; hooks only pass through */
static std::atomic<int> g_hooked{0};
static std::atomic<int> g_assertions{0};
/* Frame counters, read by the game-thread check (Tick) */
static std::atomic<uint64_t> g_nPresent{0}, g_nPresent1{0}, g_nEcl{0}, g_nDraws{0};

/* ---- log and status (any thread) ------------------------------------------------------------------------------------ */
static SRWLOCK g_statusLock = SRWLOCK_INIT;
static void Status(const char* text)
{
    static char last[192];
    AcquireSRWLockExclusive(&g_statusLock);
    int same = strcmp(last, text) == 0;
    if (!same) snprintf(last, sizeof last, "%s", text);
    ReleaseSRWLockExclusive(&g_statusLock);
    if (same || !hf) return;
    hf->log(g_mod, "%s", text);
    if (hf->size >= offsetof(HfApi, set_status) + sizeof(void*)) hf->set_status(g_mod, text);
}

static void Fail(const char* why)
{
    if (g_off.exchange(1)) return;
    char text[192];
    snprintf(text, sizeof text, "off for this session: %s", why);
    Status(text);
}

void CookieImGuiAssert(const char* expr, const char* file, int line)
{
    if (g_assertions++ < 3 && hf) hf->log(g_mod, "imgui check failed: %s (%s:%d)", expr, file, line);
    Fail("an ImGui check failed (see the log)");
}

/* ---- layers (any thread) ------------------------------------------------------------------------------------------- */
struct Layer { char owner[48]; uint32_t count; CoShape* shapes; };
static SRWLOCK g_layerLock = SRWLOCK_INIT;
static Layer g_layers[MAX_LAYERS];
static int g_nlayers;
static std::atomic<uint32_t> g_total{0};      /* shapes in every layer */
static std::atomic<uint32_t> g_layerVersion{1};
static std::atomic<float> g_screenW{0}, g_screenH{0};

static int SetLayer(const char* owner, const CoShape* shapes, uint32_t count)
{
    if (!owner || !owner[0] || strlen(owner) >= sizeof g_layers[0].owner || count > CO_MAX_SHAPES || (count && !shapes)) return 1;
    if (g_off && count) return 1;
    int result = 0;
    AcquireSRWLockExclusive(&g_layerLock);
    int at = -1;
    for (int i = 0; i < g_nlayers; i++) if (strcmp(g_layers[i].owner, owner) == 0) at = i;
    if (count == 0)
    {
        if (at >= 0) { free(g_layers[at].shapes); g_layers[at] = g_layers[--g_nlayers]; memset(&g_layers[g_nlayers], 0, sizeof(Layer)); }
    }
    else
    {
        if (at < 0 && g_nlayers < MAX_LAYERS)
        {
            CoShape* buf = (CoShape*)malloc(sizeof(CoShape) * CO_MAX_SHAPES);
            if (buf) { at = g_nlayers++; snprintf(g_layers[at].owner, sizeof g_layers[at].owner, "%s", owner); g_layers[at].shapes = buf; }
        }
        if (at < 0) result = 1;
        else
        {
            memcpy(g_layers[at].shapes, shapes, sizeof(CoShape) * count);
            for (uint32_t i = 0; i < count; i++) g_layers[at].shapes[i].text[CO_TEXT_MAX - 1] = 0;
            g_layers[at].count = count;
        }
    }
    uint32_t total = 0;
    for (int i = 0; i < g_nlayers; i++) total += g_layers[i].count;
    g_total = total;
    g_layerVersion++;
    ReleaseSRWLockExclusive(&g_layerLock);
    return result;
}

static int Screen(float* w, float* h)
{
    float sw = g_screenW, sh = g_screenH;
    if (sw <= 0 || sh <= 0) return 0;
    if (w) *w = sw;
    if (h) *h = sh;
    return 1;
}
static int Ready(void) { return g_hooked && !g_off; }

/* ---- 1.1.0: screenshots ------------------------------------------------------------------------------------------------ */
#define CAP_MAX 400
static SRWLOCK g_capLock = SRWLOCK_INIT;
static char g_capTag[48];                       /* the asked shot's tag (file-name safe) */
static std::atomic<int> g_capWant{0};           /* 1: a shot is asked for */
static std::atomic<int> g_capPhase{0};          /* 0 idle, 1 the GPU is copying, 2 our thread is writing */
static std::atomic<int> g_capCount{0}, g_capFails{0};
static int Capture(const char* tag)
{
    if (g_off || !g_hooked || g_capCount.load() + g_capFails.load() >= CAP_MAX || g_capWant.load() || g_capPhase.load()) return 1;
    AcquireSRWLockExclusive(&g_capLock);
    size_t n = 0;
    for (const char* p = tag ? tag : ""; *p && n < sizeof g_capTag - 1; p++)
    {
        char c = *p;
        g_capTag[n++] = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' ? c : '_';
    }
    g_capTag[n] = 0;
    ReleaseSRWLockExclusive(&g_capLock);
    g_capWant = 1;
    return 0;
}
static int Captures(void) { return g_capCount.load(); }

static const CoApi kApi = {COOKIE_OVERLAY_VERSION, sizeof(CoApi), SetLayer, Screen, Ready, Capture, Captures};
extern "C" __declspec(dllexport) const CoApi* cookie_overlay_api(void) { return &kApi; }

/* ---- the game's direct queues ----------------------------------------------------------------------------------------- */
typedef HRESULT(STDMETHODCALLTYPE* PresentFn)(IDXGISwapChain*, UINT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* Present1Fn)(IDXGISwapChain1*, UINT, UINT, const DXGI_PRESENT_PARAMETERS*);
typedef HRESULT(STDMETHODCALLTYPE* ResizeFn)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
typedef HRESULT(STDMETHODCALLTYPE* Resize1Fn)(IDXGISwapChain3*, UINT, UINT, UINT, DXGI_FORMAT, UINT, const UINT*, IUnknown* const*);
typedef void(STDMETHODCALLTYPE* EclFn)(ID3D12CommandQueue*, UINT, ID3D12CommandList* const*);
static PresentFn g_present;
static Present1Fn g_present1;
static ResizeFn g_resize;
static Resize1Fn g_resize1;
static EclFn g_ecl;

static DWORD g_tls = TLS_OUT_OF_INDEXES;               /* per thread: the direct queue it last executed on */
static std::atomic<ID3D12CommandQueue*> g_firstDirect{nullptr};
static std::atomic<ID3D12CommandQueue*> g_queues[16];  /* queue -> type cache */
static std::atomic<int> g_queueTypes[16];

static int QueueType(ID3D12CommandQueue* q)
{
    for (int i = 0; i < 16; i++)
        if (g_queues[i].load() == q) { int t = g_queueTypes[i].load(); if (t >= 0) return t; break; }
    D3D12_COMMAND_QUEUE_DESC d = q->GetDesc();
    for (int i = 0; i < 16; i++)
    {
        ID3D12CommandQueue* none = nullptr;
        if (g_queues[i].compare_exchange_strong(none, q)) { g_queueTypes[i] = (int)d.Type; break; }
        if (none == q) break;
    }
    return (int)d.Type;
}

static void STDMETHODCALLTYPE EclDetour(ID3D12CommandQueue* q, UINT n, ID3D12CommandList* const* lists)
{
    g_nEcl++;
    if (!g_off && q && g_tls != TLS_OUT_OF_INDEXES && TlsGetValue(g_tls) != (void*)q && QueueType(q) == D3D12_COMMAND_LIST_TYPE_DIRECT)
    {
        TlsSetValue(g_tls, q);
        ID3D12CommandQueue* none = nullptr;
        g_firstDirect.compare_exchange_strong(none, q);
    }
    g_ecl(q, n, lists);
}

/* ---- drawing (the presenting thread only) ------------------------------------------------------------------------------ */
static IDXGISwapChain* g_scKey;   /* the swap chain we draw on, as Present sees it */
static IDXGISwapChain3* g_sc;
static ID3D12Device* g_dev;
static ID3D12CommandQueue* g_queue;
static ID3D12DescriptorHeap* g_rtvHeap;
static ID3D12DescriptorHeap* g_srvHeap;
static UINT g_rtvSize;
static ID3D12CommandAllocator* g_alloc[SLOTS];
static UINT64 g_slotFence[SLOTS];
static ID3D12GraphicsCommandList* g_list;
static ID3D12Fence* g_fence;
static UINT64 g_fenceValue;
static HANDLE g_event;
static ID3D12Resource* g_buf[MAX_BUFFERS];
static UINT g_nbuf, g_width, g_height;
static DXGI_FORMAT g_fmt = DXGI_FORMAT_UNKNOWN, g_imguiFmt = DXGI_FORMAT_UNKNOWN;
static bool g_buffersReady, g_backendReady, g_announced;
static uint64_t g_drawn;
static int g_swaps;
static ImFont* g_font;
static IDXGISwapChain* g_sizeKey;
static std::atomic<int> g_sizeDirty{1};
static CoShape* g_draw;           /* the layers as last copied */
static uint32_t g_ndraw, g_drawVersion;
static DWORD g_presentThread;
static int g_inPresent;

#define TRY(hr, why) do { if (FAILED(hr)) { char m_[160]; snprintf(m_, sizeof m_, "%s (0x%08lX)", why, (unsigned long)(hr)); Fail(m_); return false; } } while (0)

/* 1.0.0-cookie.5: a GPU that is over a second behind (a loading hitch, alt-tab, a shader compile) no longer switches the
 * overlay off for the session. The frame is skipped; while the GPU is behind, later frames only look at the fence (no
 * wait), so it costs the game one second once per episode, not per frame. Off for good only after GPU_BEHIND_MAX episodes. */
#define GPU_BEHIND_MAX 20
static DWORD g_gpuWaitMs = 1000;
static bool g_gpuBehind;
static int g_gpuBehindCount;
static ULONGLONG g_gpuBehindSince;

/* 0: the GPU has finished our work up to `value`; 1: not within `ms`; -1: the wait itself failed. Checks the fence
 * itself after every wake: the event may still be set from an earlier, lower value. */
static int WaitDone(UINT64 value, DWORD ms)
{
    if (!g_fence || g_fence->GetCompletedValue() >= value) return 0;
    if (ms == 0) return 1;
    ResetEvent(g_event);
    if (FAILED(g_fence->SetEventOnCompletion(value, g_event))) return -1;
    ULONGLONG until = GetTickCount64() + ms;
    for (;;)
    {
        if (g_fence->GetCompletedValue() >= value) return 0;
        ULONGLONG now = GetTickCount64();
        if (now >= until) return 1;
        WaitForSingleObject(g_event, (DWORD)(until - now));
    }
}

/* True when our work up to `value` is done and its allocator / resources may be reused; false: skip this frame. */
static bool GpuDone(UINT64 value)
{
    int r = WaitDone(value, g_gpuBehind ? 0 : g_gpuWaitMs);
    if (r < 0) { Fail("could not wait for the GPU"); return false; }
    if (r == 0)
    {
        if (g_gpuBehind)
        {
            g_gpuBehind = false;
            if (g_gpuBehindCount <= 5) hf->log(g_mod, "the GPU caught up after %llu ms: drawing again", (unsigned long long)(GetTickCount64() - g_gpuBehindSince));
        }
        return true;
    }
    if (!g_gpuBehind)
    {
        g_gpuBehind = true;
        g_gpuBehindSince = GetTickCount64();
        if (++g_gpuBehindCount > GPU_BEHIND_MAX) { Fail("the GPU kept falling more than a second behind the overlay"); return false; }
        if (g_gpuBehindCount <= 5) hf->log(g_mod, "the GPU has not finished the overlay's earlier frame after %lu ms: not drawing until it has (time %d)", (unsigned long)g_gpuWaitMs, g_gpuBehindCount);
    }
    return false;
}

static void ReleaseBuffers(void)
{
    /* nothing of ours holds a back buffer (cookie.4), so a GPU that is behind here costs nothing: only say so */
    if (WaitDone(g_fenceValue, g_gpuWaitMs) != 0 && hf) hf->log(g_mod, "the GPU had not finished the overlay's last frame before a resize / new swap chain");
    for (UINT i = 0; i < MAX_BUFFERS; i++) if (g_buf[i]) { g_buf[i]->Release(); g_buf[i] = nullptr; }
    g_buffersReady = false;
}

static void SrvAlloc(ImGui_ImplDX12_InitInfo* info, D3D12_CPU_DESCRIPTOR_HANDLE* cpu, D3D12_GPU_DESCRIPTOR_HANDLE* gpu)
{
    *cpu = info->SrvDescriptorHeap->GetCPUDescriptorHandleForHeapStart();
    *gpu = info->SrvDescriptorHeap->GetGPUDescriptorHandleForHeapStart();
}
static void SrvFree(ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE, D3D12_GPU_DESCRIPTOR_HANDLE) {}

static void LoadFont(void)
{
    ImGuiIO& io = ImGui::GetIO();
    char dir[MAX_PATH];
    UINT n = GetWindowsDirectoryA(dir, MAX_PATH);
    static const char* names[] = {"bahnschrift.ttf", "segoeuib.ttf", "arialbd.ttf"};
    if (n > 0 && n < MAX_PATH - 40)
        for (const char* name : names)
        {
            char path[MAX_PATH];
            snprintf(path, sizeof path, "%s\\Fonts\\%s", dir, name);
            if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) continue;
            ImFontConfig cfg;
            cfg.OversampleH = 2; cfg.OversampleV = 2;
            g_font = io.Fonts->AddFontFromFileTTF(path, FONT_PIXELS, &cfg);
            if (g_font) { hf->log(g_mod, "font: %s", name); return; }
        }
    g_font = io.Fonts->AddFontDefault();
    hf->log(g_mod, "font: ImGui's default");
}

/* The game's device and direct queue, our heaps, allocators, list and fence. */
static bool InitDevice(IDXGISwapChain* sc)
{
    TRY(sc->QueryInterface(IID_PPV_ARGS(&g_sc)), "the swap chain is not a DXGI 1.4 one");
    TRY(g_sc->GetDevice(IID_PPV_ARGS(&g_dev)), "the swap chain has no D3D12 device");
    ID3D12CommandQueue* candidates[2] = {g_tls != TLS_OUT_OF_INDEXES ? (ID3D12CommandQueue*)TlsGetValue(g_tls) : nullptr, g_firstDirect.load()};
    for (ID3D12CommandQueue* q : candidates)
    {
        if (!q) continue;
        ID3D12Device* d = nullptr;
        if (SUCCEEDED(q->GetDevice(IID_PPV_ARGS(&d))))
        {
            bool same = d == g_dev;
            d->Release();
            if (same) { g_queue = q; break; }
        }
    }
    if (!g_queue)
    {
        /* cookie.5: "not yet" is not an error: let go of what was taken and look again next frame; off only after ~10 s of frames */
        static int s_tries;
        g_sc->Release(); g_sc = nullptr;
        g_dev->Release(); g_dev = nullptr;
        if (++s_tries >= 600) Fail("no direct queue of the game's device seen in 600 frames");
        return false;
    }
    g_queue->AddRef();
    D3D12_DESCRIPTOR_HEAP_DESC rtv = {};
    rtv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV; rtv.NumDescriptors = MAX_BUFFERS;
    TRY(g_dev->CreateDescriptorHeap(&rtv, IID_PPV_ARGS(&g_rtvHeap)), "could not make the render-target heap");
    g_rtvSize = g_dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    D3D12_DESCRIPTOR_HEAP_DESC srv = {};
    srv.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV; srv.NumDescriptors = 1; srv.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    TRY(g_dev->CreateDescriptorHeap(&srv, IID_PPV_ARGS(&g_srvHeap)), "could not make the font's heap");
    for (int i = 0; i < SLOTS; i++)
        TRY(g_dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&g_alloc[i])), "could not make a command allocator");
    TRY(g_dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, g_alloc[0], nullptr, IID_PPV_ARGS(&g_list)), "could not make the command list");
    g_list->Close();
    TRY(g_dev->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&g_fence)), "could not make the fence");
    g_event = CreateEventA(nullptr, FALSE, FALSE, nullptr);
    if (!g_event) { Fail("could not make the fence event"); return false; }
    g_scKey = sc;
    return true;
}

static bool InitBuffers(void)
{
    DXGI_SWAP_CHAIN_DESC d;
    TRY(g_sc->GetDesc(&d), "could not read the swap chain");
    if (d.BufferCount == 0 || d.BufferCount > MAX_BUFFERS) { Fail("the swap chain has too many buffers"); return false; }
    g_nbuf = d.BufferCount; g_width = d.BufferDesc.Width; g_height = d.BufferDesc.Height; g_fmt = d.BufferDesc.Format;
    /* 1.0.0-cookie.4: no back buffer is kept. Until now all of them were held between frames and let go in the
     * ResizeBuffers hook; another overlay hooking over ours (RivaTuner) can keep that call from us, and a resize with a
     * buffer still referenced fails. Each frame takes the one buffer it draws into and gives it back (Draw). */
    g_buffersReady = true;
    return true;
}

static bool InitImGui(void)
{
    if (g_backendReady && g_imguiFmt == g_fmt) return true;
    if (g_backendReady)
    {
        if (!GpuDone(g_fenceValue)) return false;   /* cookie.5: never shut the backend down under work the GPU still has (it was, on a timeout) */
        ImGui_ImplDX12_Shutdown(); g_backendReady = false;
    }
    if (!ImGui::GetCurrentContext())
    {
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        LoadFont();
    }
    ImGui_ImplDX12_InitInfo info;
    info.Device = g_dev; info.CommandQueue = g_queue; info.NumFramesInFlight = SLOTS;
    info.RTVFormat = g_fmt; info.DSVFormat = DXGI_FORMAT_UNKNOWN;
    info.SrvDescriptorHeap = g_srvHeap; info.SrvDescriptorAllocFn = SrvAlloc; info.SrvDescriptorFreeFn = SrvFree;
    if (!ImGui_ImplDX12_Init(&info)) { Fail("ImGui's DirectX 12 backend did not start"); return false; }
    g_backendReady = true;
    g_imguiFmt = g_fmt;
    return true;
}

static ImU32 Col(uint32_t argb) { return IM_COL32((argb >> 16) & 255u, (argb >> 8) & 255u, argb & 255u, argb >> 24); }
static bool Sane(float v) { return isfinite(v) && v > -100000.0f && v < 100000.0f; }

static void DrawShapes(ImDrawList* dl)
{
    if (g_drawVersion != g_layerVersion.load())
    {
        AcquireSRWLockShared(&g_layerLock);
        g_drawVersion = g_layerVersion.load();
        g_ndraw = 0;
        for (int i = 0; i < g_nlayers; i++)
        {
            memcpy(g_draw + g_ndraw, g_layers[i].shapes, sizeof(CoShape) * g_layers[i].count);
            g_ndraw += g_layers[i].count;
        }
        ReleaseSRWLockShared(&g_layerLock);
    }
    for (uint32_t i = 0; i < g_ndraw; i++)
    {
        const CoShape& s = g_draw[i];
        if (!Sane(s.x) || !Sane(s.y) || !Sane(s.w) || !Sane(s.h)) continue;
        ImU32 c = Col(s.color);
        if (s.kind == CO_RECT) dl->AddRectFilled(ImVec2(s.x, s.y), ImVec2(s.x + s.w, s.y + s.h), c);
        else if (s.kind == CO_TRIANGLE)
        {
            if (Sane(s.x2) && Sane(s.y2) && Sane(s.x3) && Sane(s.y3)) dl->AddTriangleFilled(ImVec2(s.x, s.y), ImVec2(s.x2, s.y2), ImVec2(s.x3, s.y3), c);
        }
        else if (s.kind == CO_TEXT && g_font && s.text[0])
        {
            float size = s.size > 1.0f && s.size < 400.0f ? s.size : 16.0f;
            ImVec2 ts = g_font->CalcTextSizeA(size, FLT_MAX, 0.0f, s.text);
            if ((s.flags & CO_FIT) && s.w > 1.0f && ts.x > s.w) { size *= s.w / ts.x; ts = g_font->CalcTextSizeA(size, FLT_MAX, 0.0f, s.text); }
            float x = s.x + ((s.flags & CO_CENTER_X) ? (s.w - ts.x) * 0.5f : 0.0f);
            float y = s.y + ((s.flags & CO_CENTER_Y) ? (s.h - ts.y) * 0.5f : 0.0f);
            dl->AddText(g_font, size, ImVec2(x, y), c, s.text);
        }
    }
}

static void Barrier(ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    D3D12_RESOURCE_BARRIER b = {};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    g_list->ResourceBarrier(1, &b);
}

static void NoteSize(IDXGISwapChain* sc)
{
    DXGI_SWAP_CHAIN_DESC d;   /* every frame: a resize may not pass our hook (see InitBuffers) */
    if (FAILED(sc->GetDesc(&d))) return;
    g_screenW = (float)d.BufferDesc.Width; g_screenH = (float)d.BufferDesc.Height;
    g_sizeKey = sc; g_sizeDirty = 0;
}

/* ---- 1.1.0: the shot's readback (presenting thread) and its file (our thread) ---- */
static ID3D12Resource* g_capBuf;
static UINT64 g_capBufSize, g_capFence;
static D3D12_PLACED_SUBRESOURCE_FOOTPRINT g_capFp;
static UINT g_capW, g_capH;
static DXGI_FORMAT g_capFmt;
static char g_capFile[48];
static bool CapFormatOk(DXGI_FORMAT f)
{
    return f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB
        || f == DXGI_FORMAT_R10G10B10A2_UNORM || f == DXGI_FORMAT_R16G16B16A16_FLOAT;
}
static bool CapPrepare(ID3D12Resource* back)   /* the readback buffer for this back buffer; false: no shot this frame */
{
    D3D12_RESOURCE_DESC d = back->GetDesc();
    if (!CapFormatOk(d.Format))
    {
        g_capWant = 0; g_capFails++;
        hf->log(g_mod, "capture: the game's frames are format %d: no shot (8-bit RGBA / BGRA, 10-bit and 16-bit float only)", (int)d.Format);
        return false;
    }
    UINT64 total = 0;
    g_dev->GetCopyableFootprints(&d, 0, 1, 0, &g_capFp, nullptr, nullptr, &total);
    if (!g_capBuf || g_capBufSize < total)
    {
        if (g_capBuf) { g_capBuf->Release(); g_capBuf = nullptr; }
        D3D12_HEAP_PROPERTIES hp = {}; hp.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC b = {};
        b.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER; b.Width = total; b.Height = 1; b.DepthOrArraySize = 1; b.MipLevels = 1;
        b.SampleDesc.Count = 1; b.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(g_dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &b, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&g_capBuf))))
        {
            g_capBuf = nullptr; g_capWant = 0; g_capFails++;
            hf->log(g_mod, "capture: could not make the readback buffer (%llu bytes): no shot", (unsigned long long)total);
            return false;
        }
        g_capBufSize = total;
    }
    g_capW = (UINT)d.Width; g_capH = d.Height; g_capFmt = d.Format;
    return true;
}
static void CapRecord(ID3D12Resource* back)
{
    D3D12_TEXTURE_COPY_LOCATION dst = {}, src = {};
    dst.pResource = g_capBuf; dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT; dst.PlacedFootprint = g_capFp;
    src.pResource = back; src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX; src.SubresourceIndex = 0;
    Barrier(back, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
    g_list->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
    Barrier(back, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
}
static float Half(uint16_t h)
{
    uint32_t e = (h >> 10) & 31u, m = h & 1023u;
    float v = e == 0 ? m / 16777216.0f : e == 31 ? 65504.0f : ldexpf(1.0f + m / 1024.0f, (int)e - 15);
    return (h & 0x8000u) ? -v : v;
}
static const GUID kClsidWic = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const GUID kIidWicFactory = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
static const GUID kJpeg = {0x19e4a5aa, 0x5662, 0x4fc5, {0xa0, 0xc0, 0x17, 0x58, 0x02, 0x8e, 0x10, 0x57}};
static const GUID kBgr24 = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0c}};
typedef HRESULT(WINAPI* CoInitExFn)(void*, DWORD);
typedef void(WINAPI* CoUninitFn)(void);
typedef HRESULT(WINAPI* CoCreateFn)(REFCLSID, IUnknown*, DWORD, REFIID, void**);
static bool WriteJpeg(const wchar_t* path, const uint8_t* bgr, UINT w, UINT h, char* why, size_t whyLen)   /* our thread */
{
    static HMODULE ole = LoadLibraryA("ole32.dll");
    CoInitExFn init = ole ? (CoInitExFn)(void*)GetProcAddress(ole, "CoInitializeEx") : nullptr;
    CoUninitFn uninit = ole ? (CoUninitFn)(void*)GetProcAddress(ole, "CoUninitialize") : nullptr;
    CoCreateFn create = ole ? (CoCreateFn)(void*)GetProcAddress(ole, "CoCreateInstance") : nullptr;
    if (!init || !uninit || !create) { snprintf(why, whyLen, "no ole32"); return false; }
    HRESULT ci = init(nullptr, 0 /* COINIT_MULTITHREADED */);
    IWICImagingFactory* f = nullptr; IWICStream* st = nullptr; IWICBitmapEncoder* enc = nullptr; IWICBitmapFrameEncode* fr = nullptr; IPropertyBag2* props = nullptr;
    HRESULT hr = create(kClsidWic, nullptr, CLSCTX_INPROC_SERVER, kIidWicFactory, (void**)&f);
    const char* step = "the WIC factory";
    if (SUCCEEDED(hr)) { step = "the file stream"; hr = f->CreateStream(&st); }
    if (SUCCEEDED(hr)) hr = st->InitializeFromFilename(path, GENERIC_WRITE);
    if (SUCCEEDED(hr)) { step = "the JPEG encoder"; hr = f->CreateEncoder(kJpeg, nullptr, &enc); }
    if (SUCCEEDED(hr)) hr = enc->Initialize(st, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) { step = "the frame"; hr = enc->CreateNewFrame(&fr, &props); }
    if (SUCCEEDED(hr) && props)
    {
        PROPBAG2 opt = {}; opt.pstrName = (LPOLESTR)L"ImageQuality";
        VARIANT v; memset(&v, 0, sizeof v); v.vt = VT_R4; v.fltVal = 0.88f;
        props->Write(1, &opt, &v);   /* a refusal keeps the default quality */
    }
    if (SUCCEEDED(hr)) hr = fr->Initialize(props);
    if (SUCCEEDED(hr)) hr = fr->SetSize(w, h);
    WICPixelFormatGUID pf = kBgr24;
    if (SUCCEEDED(hr)) hr = fr->SetPixelFormat(&pf);
    if (SUCCEEDED(hr) && memcmp(&pf, &kBgr24, sizeof pf) != 0) { step = "the pixel format"; hr = E_FAIL; }
    if (SUCCEEDED(hr)) { step = "the pixels"; hr = fr->WritePixels(h, w * 3, w * 3 * h, (BYTE*)bgr); }
    if (SUCCEEDED(hr)) { step = "committing"; hr = fr->Commit(); }
    if (SUCCEEDED(hr)) hr = enc->Commit();
    if (props) props->Release();
    if (fr) fr->Release();
    if (enc) enc->Release();
    if (st) st->Release();
    if (f) f->Release();
    if (SUCCEEDED(ci)) uninit();
    if (FAILED(hr)) { snprintf(why, whyLen, "%s failed (0x%08lX)", step, (unsigned long)hr); return false; }
    return true;
}
static DWORD WINAPI CapWriter(void*)   /* our thread: the GPU has finished the copy */
{
    ULONGLONG t0 = GetTickCount64();
    UINT w = g_capW, h = g_capH, pitch = g_capFp.Footprint.RowPitch;
    DXGI_FORMAT fmt = g_capFmt;
    uint8_t* bgr = (uint8_t*)malloc((size_t)w * h * 3);
    char why[160] = "";
    bool ok = bgr != nullptr;
    if (!ok) snprintf(why, sizeof why, "out of memory");
    void* mapped = nullptr;
    D3D12_RANGE r = {0, (SIZE_T)g_capBufSize};
    if (ok && FAILED(g_capBuf->Map(0, &r, &mapped))) { ok = false; snprintf(why, sizeof why, "could not map the readback buffer"); }
    if (ok)
    {
        const uint8_t* base = (const uint8_t*)mapped + g_capFp.Offset;
        for (UINT y = 0; y < h; y++)
        {
            const uint8_t* row = base + (size_t)y * pitch;
            uint8_t* out = bgr + (size_t)y * w * 3;
            for (UINT x = 0; x < w; x++, out += 3)
            {
                if (fmt == DXGI_FORMAT_B8G8R8A8_UNORM || fmt == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) { const uint8_t* p = row + x * 4; out[0] = p[0]; out[1] = p[1]; out[2] = p[2]; }
                else if (fmt == DXGI_FORMAT_R10G10B10A2_UNORM)
                {
                    uint32_t v; memcpy(&v, row + x * 4, 4);
                    out[2] = (uint8_t)((v & 1023u) >> 2); out[1] = (uint8_t)(((v >> 10) & 1023u) >> 2); out[0] = (uint8_t)(((v >> 20) & 1023u) >> 2);
                }
                else if (fmt == DXGI_FORMAT_R16G16B16A16_FLOAT)
                {
                    uint16_t c[4]; memcpy(c, row + x * 8, 8);
                    for (int k = 0; k < 3; k++)
                    {
                        float f = Half(c[k]); f = f < 0 ? 0 : f > 1 ? 1 : f;
                        out[2 - k] = (uint8_t)(powf(f, 1.0f / 2.2f) * 255.0f + 0.5f);
                    }
                }
                else { const uint8_t* p = row + x * 4; out[0] = p[2]; out[1] = p[1]; out[2] = p[0]; }
            }
        }
        D3D12_RANGE none = {0, 0};
        g_capBuf->Unmap(0, &none);
    }
    char path[MAX_PATH * 3] = "";
    const char* dir = hf->size >= offsetof(HfApi, logs_folder) + sizeof(void*) && hf->logs_folder ? hf->logs_folder(g_mod) : "";
    int n = g_capCount.load() + g_capFails.load() + 1;
    if (ok && (!dir || !dir[0])) { ok = false; snprintf(why, sizeof why, "no logs folder"); }
    if (ok)
    {
        snprintf(path, sizeof path, "%s\\shot-%03d-%s.jpg", dir, n, g_capFile[0] ? g_capFile : "shot");
        wchar_t wpath[MAX_PATH * 2];
        if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, wpath, MAX_PATH * 2)) { ok = false; snprintf(why, sizeof why, "the path does not convert"); }
        else ok = WriteJpeg(wpath, bgr, w, h, why, sizeof why);
    }
    free(bgr);
    if (ok) { g_capCount++; hf->log(g_mod, "capture %d: shot-%03d-%s.jpg (%ux%u, format %d, %llu ms)", n, n, g_capFile[0] ? g_capFile : "shot", w, h, (int)fmt, (unsigned long long)(GetTickCount64() - t0)); }
    else { g_capFails++; hf->log(g_mod, "capture %d failed: %s", n, why); }
    g_capPhase = 0;
    return 0;
}
static void CapPoll(void)   /* presenting thread: a copy the GPU has finished goes to our writer thread */
{
    if (g_capPhase.load() != 1 || !g_fence || g_fence->GetCompletedValue() < g_capFence) return;
    g_capPhase = 2;
    HANDLE t = CreateThread(nullptr, 0, CapWriter, nullptr, 0, nullptr);
    if (t) CloseHandle(t);
    else { g_capFails++; g_capPhase = 0; hf->log(g_mod, "capture: could not start the writer thread"); }
}

static bool Draw(IDXGISwapChain* sc)
{
    NoteSize(sc);
    CapPoll();   /* 1.1.0 */
    bool layers = g_total.load() != 0, cap = g_capWant.load() != 0 && g_capPhase.load() == 0;
    if (!layers && !cap) return true;
    static bool s_first;
    if (layers && !s_first) { s_first = true; hf->log(g_mod, "first frame with a layer to draw: swap chain %p, thread %lu", (void*)sc, GetCurrentThreadId()); }
    if (sc != g_scKey)
    {
        if (g_scKey)
        {
            if (++g_swaps > 10) { Fail("the game keeps switching swap chains"); return false; }
            ReleaseBuffers();
            IDXGISwapChain3* next = nullptr;
            ID3D12Device* dev = nullptr;
            TRY(sc->QueryInterface(IID_PPV_ARGS(&next)), "the new swap chain is not a DXGI 1.4 one");
            if (FAILED(next->GetDevice(IID_PPV_ARGS(&dev))) || dev != g_dev) { if (dev) dev->Release(); next->Release(); Fail("the new swap chain is on another device"); return false; }
            dev->Release();
            g_sc->Release();
            g_sc = next; g_scKey = sc;
            hf->log(g_mod, "the game made a new swap chain: drawing on it");
        }
        else if (!InitDevice(sc)) return false;
    }
    if (!InitBuffers()) return false;   /* size, format and count as they are for this frame */
    if (layers && !InitImGui()) return false;
    UINT slot = (UINT)(g_drawn % SLOTS);
    if (!GpuDone(g_slotFence[slot])) return false;
    UINT bi = g_sc->GetCurrentBackBufferIndex();
    if (bi >= g_nbuf) { Fail("back buffer index out of range"); return false; }
    TRY(g_alloc[slot]->Reset(), "could not reset a command allocator");
    TRY(g_list->Reset(g_alloc[slot], nullptr), "could not reset the command list");
    if (layers)
    {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2((float)g_width, (float)g_height);
        io.DeltaTime = 1.0f / 60.0f;
        ImGui_ImplDX12_NewFrame();
        if (g_off) { g_list->Close(); return false; }
        ImGui::NewFrame();
        DrawShapes(ImGui::GetForegroundDrawList());
        ImGui::Render();
        if (g_off) { g_list->Close(); return false; }
    }
    D3D12_CPU_DESCRIPTOR_HANDLE rtv = g_rtvHeap->GetCPUDescriptorHandleForHeapStart();
    ID3D12Resource* back = nullptr;   /* this frame's back buffer: ours only until the list is handed over */
    if (FAILED(g_sc->GetBuffer(bi, IID_PPV_ARGS(&back))) || back == nullptr) { g_list->Close(); Fail("could not get the back buffer"); return false; }
    bool shot = cap && CapPrepare(back);   /* 1.1.0: copied before our layers go on: the game's frame alone */
    if (shot) CapRecord(back);
    if (layers)
    {
        g_dev->CreateRenderTargetView(back, nullptr, rtv);
        Barrier(back, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
        g_list->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
        g_list->SetDescriptorHeaps(1, &g_srvHeap);
        ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), g_list);
        Barrier(back, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    }
    HRESULT closed = g_list->Close();
    ID3D12CommandList* lists[] = {g_list};
    if (SUCCEEDED(closed)) g_ecl(g_queue, 1, lists);
    back->Release();   /* the swap chain keeps it alive; we hold nothing a resize would trip over */
    TRY(closed, "could not close the command list");
    TRY(g_queue->Signal(g_fence, ++g_fenceValue), "could not signal the fence");
    g_slotFence[slot] = g_fenceValue;
    if (shot)
    {
        AcquireSRWLockShared(&g_capLock);
        memcpy(g_capFile, g_capTag, sizeof g_capFile);
        ReleaseSRWLockShared(&g_capLock);
        g_capFence = g_fenceValue; g_capPhase = 1; g_capWant = 0;
    }
    g_drawn++;
    if (!layers) return true;
    g_nDraws++;
    if (!g_announced)
    {
        g_announced = true;
        char text[192];
        snprintf(text, sizeof text, "drawing over the game (D3D12, %ux%u, format %d, %u buffers)", g_width, g_height, (int)g_fmt, g_nbuf);
        Status(text);
    }
    return true;
}

static void BeforePresent(IDXGISwapChain* sc, UINT flags)
{
    if (g_off || (flags & DXGI_PRESENT_TEST) || g_inPresent) return;
    g_inPresent = 1;
    g_presentThread = GetCurrentThreadId();
    Draw(sc);
    g_inPresent = 0;
}

/* 1.0.0-cookie.3: a present may pass through more than one of our detours (the first hook and the ones put in front of
 * other overlays, below): the outermost draws, the inner ones only pass it on. */
#define AGAIN 3
static DWORD g_tlsPresent = TLS_OUT_OF_INDEXES;   /* per thread: inside one of our present detours */
static PresentFn g_presentAgain[AGAIN];
static Present1Fn g_present1Again[AGAIN];
static bool EnterPresent(void)
{
    if (g_tlsPresent == TLS_OUT_OF_INDEXES) return true;
    if (TlsGetValue(g_tlsPresent) != nullptr) return false;
    TlsSetValue(g_tlsPresent, (void*)1);
    return true;
}
static void LeavePresent(bool outer) { if (outer && g_tlsPresent != TLS_OUT_OF_INDEXES) TlsSetValue(g_tlsPresent, nullptr); }
static HRESULT PresentThrough(IDXGISwapChain* sc, UINT sync, UINT flags, PresentFn next)
{
    bool outer = EnterPresent();
    if (outer) { g_nPresent++; BeforePresent(sc, flags); }
    HRESULT r = next(sc, sync, flags);
    LeavePresent(outer);
    return r;
}
static HRESULT Present1Through(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p, Present1Fn next)
{
    bool outer = EnterPresent();
    if (outer) { g_nPresent1++; BeforePresent(sc, flags); }
    HRESULT r = next(sc, sync, flags, p);
    LeavePresent(outer);
    return r;
}
static HRESULT STDMETHODCALLTYPE PresentDetour(IDXGISwapChain* sc, UINT sync, UINT flags) { return PresentThrough(sc, sync, flags, g_present); }
static HRESULT STDMETHODCALLTYPE Present1Detour(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p)
{ return Present1Through(sc, sync, flags, p, g_present1); }
static HRESULT STDMETHODCALLTYPE PresentAgain0(IDXGISwapChain* sc, UINT sync, UINT flags) { return PresentThrough(sc, sync, flags, g_presentAgain[0]); }
static HRESULT STDMETHODCALLTYPE PresentAgain1(IDXGISwapChain* sc, UINT sync, UINT flags) { return PresentThrough(sc, sync, flags, g_presentAgain[1]); }
static HRESULT STDMETHODCALLTYPE PresentAgain2(IDXGISwapChain* sc, UINT sync, UINT flags) { return PresentThrough(sc, sync, flags, g_presentAgain[2]); }
static HRESULT STDMETHODCALLTYPE Present1Again0(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p)
{ return Present1Through(sc, sync, flags, p, g_present1Again[0]); }
static HRESULT STDMETHODCALLTYPE Present1Again1(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p)
{ return Present1Through(sc, sync, flags, p, g_present1Again[1]); }
static HRESULT STDMETHODCALLTYPE Present1Again2(IDXGISwapChain1* sc, UINT sync, UINT flags, const DXGI_PRESENT_PARAMETERS* p)
{ return Present1Through(sc, sync, flags, p, g_present1Again[2]); }
static void* const kPresentAgain[AGAIN] = {(void*)PresentAgain0, (void*)PresentAgain1, (void*)PresentAgain2};
static void* const kPresent1Again[AGAIN] = {(void*)Present1Again0, (void*)Present1Again1, (void*)Present1Again2};
static void BeforeResize(IDXGISwapChain* sc)
{
    g_sizeDirty = 1;
    if (!g_off && sc == g_scKey && g_buffersReady) ReleaseBuffers();
}
static HRESULT STDMETHODCALLTYPE ResizeDetour(IDXGISwapChain* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT flags)
{
    BeforeResize(sc);
    return g_resize(sc, n, w, h, f, flags);
}
static HRESULT STDMETHODCALLTYPE Resize1Detour(IDXGISwapChain3* sc, UINT n, UINT w, UINT h, DXGI_FORMAT f, UINT flags, const UINT* mask, IUnknown* const* queues)
{
    BeforeResize(sc);
    return g_resize1(sc, n, w, h, f, flags, mask, queues);
}

/* ---- finding the functions: a throwaway device, queue and swap chain ------------------------------------------------- */
struct Targets { void* present; void* present1; void* resize; void* resize1; void* ecl; };

static bool FindTargets(Targets* t, char* why, size_t whySize)
{
    memset(t, 0, sizeof *t);
    HMODULE d3d12 = LoadLibraryA("d3d12.dll"), dxgi = LoadLibraryA("dxgi.dll");
    PFN_D3D12_CREATE_DEVICE create = d3d12 ? (PFN_D3D12_CREATE_DEVICE)(void*)GetProcAddress(d3d12, "D3D12CreateDevice") : nullptr;
    typedef HRESULT(WINAPI * FactoryFn)(REFIID, void**);
    FactoryFn factoryFn = dxgi ? (FactoryFn)(void*)GetProcAddress(dxgi, "CreateDXGIFactory1") : nullptr;
    if (!create || !factoryFn) { snprintf(why, whySize, "d3d12.dll / dxgi.dll not found"); return false; }
    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof wc; wc.lpfnWndProc = DefWindowProcA; wc.hInstance = GetModuleHandleA(nullptr); wc.lpszClassName = "CookieOverlayProbe";
    RegisterClassExA(&wc);
    HWND w = CreateWindowExA(0, wc.lpszClassName, "", WS_OVERLAPPEDWINDOW, 0, 0, 64, 64, nullptr, nullptr, wc.hInstance, nullptr);
    ID3D12Device* dev = nullptr; ID3D12CommandQueue* q = nullptr; IDXGIFactory2* f = nullptr; IDXGISwapChain1* sc = nullptr; IDXGISwapChain3* sc3 = nullptr;
    bool ok = false;
    HRESULT hr = w ? create(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&dev)) : E_FAIL;
    if (SUCCEEDED(hr))
    {
        D3D12_COMMAND_QUEUE_DESC qd = {};
        qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        hr = dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&q));
    }
    if (SUCCEEDED(hr)) hr = factoryFn(IID_PPV_ARGS(&f));
    if (SUCCEEDED(hr))
    {
        DXGI_SWAP_CHAIN_DESC1 sd = {};
        sd.Width = 64; sd.Height = 64; sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM; sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; sd.BufferCount = 2; sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        hr = f->CreateSwapChainForHwnd(q, w, &sd, nullptr, nullptr, &sc);
    }
    if (SUCCEEDED(hr))
    {
        void** vt = *(void***)sc;
        t->present = vt[8]; t->resize = vt[13]; t->present1 = vt[22];
        if (SUCCEEDED(sc->QueryInterface(IID_PPV_ARGS(&sc3)))) t->resize1 = (*(void***)sc3)[39];
        t->ecl = (*(void***)q)[10];
        ok = t->present && t->resize && t->ecl;
    }
    if (!ok) snprintf(why, whySize, "the probe swap chain failed (0x%08lX)", (unsigned long)hr);
    if (sc3) sc3->Release();
    if (sc) sc->Release();
    if (f) f->Release();
    if (q) q->Release();
    if (dev) dev->Release();
    if (w) DestroyWindow(w);
    UnregisterClassA(wc.lpszClassName, wc.hInstance);
    return ok;
}

/* hook_ex (SDK 13) with HOOK_PRIORITY: first in each chain. 1.0.0-cookie.1 hooked at priority 0 and the F8 editor, joining
 * later, went first: from then on not one frame reached the overlay (sessions ccc42ed1, 23ce5de7, d32c6d5c: the screen size
 * was known, a 117-shape layer was set, Draw never ran). */
static int Hook(HfMod* mod, void* target, void* detour, void** original)
{
    if (hf->size >= offsetof(HfApi, hook_ex) + sizeof(void*) && hf->hook_ex)
        return hf->hook_ex(mod, (uintptr_t)target, detour, original, HOOK_PRIORITY);
    return hf->hook(mod, (uintptr_t)target, detour, original);
}

/* ---- 1.0.0-cookie.3: staying in front of other overlays ---------------------------------------------------------------
 * Session 40b8d828: RTSSHooks64.dll (RivaTuner, MSI Afterburner) and nvspcap64.dll (GeForce overlay) were loaded, and
 * not one Present reached the overlay although it was first in HellForge's chain. An overlay that hooks Present after
 * us writes its own jump over the first bytes and passes the call on to the code as it was before, not to us
 * (HellForge's editor.cpp, Watchdog: "RivaTuner does"). The editor's answer, done here too: every 250 ms the first bytes
 * of Present and Present1 are looked at; when they jump somewhere we are not, that place is hooked (through the loader,
 * as any hook), so we run first again and then that overlay; when the code is back as it was before us and frames have
 * stopped, our own first bytes are put back. */
struct Watched
{
    const char* name; uint8_t* code; uint8_t before[8], mine[8]; uint8_t* first; int again, saidFull, saidOther, putBack;
    uint8_t* good;   /* where the code jumped while frames did reach us: a path to us, not to be hooked again */
    uint8_t* hooked[AGAIN]; void* const* detours; void** originals;
};
static Watched g_watched[2];

static bool Readable(const void* p, size_t n)
{
    MEMORY_BASIC_INFORMATION m;
    return p != nullptr && VirtualQuery(p, &m, sizeof m) && m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD)) &&
        (const uint8_t*)p + n <= (const uint8_t*)m.BaseAddress + m.RegionSize;
}
/* Where a jump at the start of some code goes: jmp rel32, jmp rel8, jmp [rip+d], mov rax, imm64 / jmp rax. NULL: no jump. */
static uint8_t* JumpTarget(const uint8_t* c)
{
    if (c[0] == 0xE9) { int32_t d; memcpy(&d, c + 1, 4); return (uint8_t*)c + 5 + d; }
    if (c[0] == 0xEB) return (uint8_t*)c + 2 + (int8_t)c[1];
    if (c[0] == 0xFF && c[1] == 0x25)
    {
        int32_t d; memcpy(&d, c + 2, 4);
        const uint8_t* slot = c + 6 + d;
        uint8_t* to = nullptr;
        if (Readable(slot, sizeof to)) memcpy(&to, slot, sizeof to);
        return to;
    }
    if (c[0] == 0x48 && c[1] == 0xB8 && c[10] == 0xFF && c[11] == 0xE0) { uint8_t* to; memcpy(&to, c + 2, sizeof to); return to; }
    return nullptr;
}
static uint8_t* LiveJump(const uint8_t* code)
{
    if (!Readable(code, 16)) return nullptr;
    uint8_t* to = JumpTarget(code);
    MEMORY_BASIC_INFORMATION m;
    const DWORD run = PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
    return to != nullptr && VirtualQuery(to, &m, sizeof m) && m.State == MEM_COMMIT && (m.Protect & run) ? to : nullptr;
}
static void ModuleOf(const void* at, char* out, size_t size)
{
    HMODULE module = nullptr;
    char path[MAX_PATH];
    snprintf(out, size, "allocated memory");
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)at, &module) ||
        !GetModuleFileNameA(module, path, MAX_PATH)) return;
    const char* name = strrchr(path, '\\');
    snprintf(out, size, "%s", name ? name + 1 : path);
}
/* Our hook in front of the place a method's code now jumps to, unless we are there already. */
static void InFront(Watched& w, uint8_t* to)
{
    for (int i = 0; i < w.again && i < AGAIN; i++) if (w.hooked[i] == to) return;
    if (w.again >= AGAIN) { if (!w.saidFull++) hf->log(g_mod, "%s was hooked over the overlay's hook %d times; not again", w.name, AGAIN); return; }
    char who[MAX_PATH];
    ModuleOf(to, who, sizeof who);
    int failed = Hook(g_mod, to, w.detours[w.again], &w.originals[w.again]);
    hf->log(g_mod, failed ? "%s: another overlay (%s, %p) hooked its code over ours; hooking in front of it failed" :
        "%s: another overlay (%s, %p) hooked its code over ours; the overlay runs first again", w.name, who, (void*)to);
    if (!failed) w.hooked[w.again++] = to;
    else w.again++;   /* not tried again every 250 ms */
}
/* The code is as it was before our hook (the other overlay took its own off, and ours went with it): ours put back,
 * eight bytes at once. false: not that case, or the code is not at an 8-byte boundary. */
static bool PutBack(Watched& w)
{
    LONG64 before, mine;
    memcpy(&before, w.before, 8); memcpy(&mine, w.mine, 8);
    DWORD protect;
    if (before == mine || ((uintptr_t)w.code & 7) != 0 || memcmp(w.code, w.before, 8) != 0 || JumpTarget(w.mine) == nullptr ||
        !VirtualProtect(w.code, 8, PAGE_EXECUTE_READWRITE, &protect)) return false;
    bool put = InterlockedCompareExchange64((volatile LONG64*)w.code, mine, before) == before;
    VirtualProtect(w.code, 8, protect, &protect);
    FlushInstructionCache(GetCurrentProcess(), w.code, 8);
    return put;
}
/* One look at one method. reached: frames came through our detours since the last look. starved: none have for two
 * seconds although the game is rendering (its queue runs lists).
 * 1.0.0-cookie.4: the hooks go in after HellForge's editor now (GameLoaded), so the jump found at that moment may be
 * another overlay's already, and the first-bytes-as-we-left-them rule of cookie.3 cannot tell. What delivers frames is
 * learned instead: a jump seen while frames reach us is a path to us (good); a jump to anywhere else while we are
 * starved is someone in front of us, and that place is hooked. Returns true when it hooked. */
static bool WatchOnce(Watched& w, bool reached, bool starved)
{
    if (w.code == nullptr || !Readable(w.code, 16)) return false;
    uint8_t* to = LiveJump(w.code);
    if (to != nullptr)
    {
        bool ours = to == w.good;
        for (int i = 0; i < w.again && i < AGAIN; i++) ours |= w.hooked[i] == to;
        if (reached) { if (!ours) w.good = to; return false; }
        if (ours || !starved) return false;
        int before = w.again;
        InFront(w, to);
        return w.again != before && w.hooked[before < AGAIN ? before : AGAIN - 1] == to;
    }
    if (reached) return false;
    if (w.putBack < 64 && PutBack(w))
    {
        if (w.putBack++ == 0) hf->log(g_mod, "%s's code was put back as it was before the overlay (another overlay took its hook off); ours is back in place (said once)", w.name);
        return false;
    }
    if (starved && memcmp(w.code, w.before, 8) != 0 && memcmp(w.code, w.mine, 8) != 0 && !w.saidOther++)
        hf->log(g_mod, "%s's code was changed by another program, not into a jump the overlay can follow (%02x %02x %02x %02x %02x); it may not draw (said once)",
            w.name, w.code[0], w.code[1], w.code[2], w.code[3], w.code[4]);
    return false;
}
/* Watch a hooked method's first bytes (our hook in place; before: the bytes read before it went in). */
static void Watch(int i, const char* name, void* code, const uint8_t before[8], void* const* detours, void** originals)
{
    Watched& w = g_watched[i];
    memset(&w, 0, sizeof w);
    w.name = name; w.detours = detours; w.originals = originals;
    if (code == nullptr || !Readable(code, 16)) return;
    memcpy(w.before, before, 8);
    memcpy(w.mine, code, 8);
    w.first = JumpTarget((const uint8_t*)code);
    w.code = (uint8_t*)code;
}

/* Game thread: while a layer is up, say every 10 s how many frames came through, and once if Present has stopped
 * reaching the overlay (the game thread still running). Only the log and status; drawing is not touched. */
static float g_since, g_stallFor;
static uint64_t g_lastFrames;                                          /* Present + Present1 at the last tick */
static uint64_t g_seenPresent, g_seenPresent1, g_seenEcl, g_seenDraws; /* at the start of the 10 s window */
static bool g_stallSaid;
/* When the hooks go in: START_AFTER_MS after the game's data is ready, all at once, on the game thread.
 * 1.1.0 and before made the throwaway device and swap chain at HF_EVENT_GAME_LOADED. That runs on the loader's watch thread
 * while the game's renderer thread is still making its own device, and the two now and then collided inside the graphics
 * driver or a DXGI wrapper: the game died about 3 s after its start (sessions dab28ea1: nvwgf2umx.dll; 68b5b0d6: ReShade's
 * dxgi.dll; both on the watch thread, both before the queue's hook). By now the game has been drawing for a while; it is
 * also when HellForge's own overlay host makes its hooks (13 of 13 sessions without a fault).
 * Five seconds, because HellForge's editor should have hooked first: 1.0.0-cookie.3 went in long before it, the editor took
 * RivaTuner's jump for its own and neither got a frame (sessions 40b8d828, 36968928). It came 1.3 to 3.9 s after the data
 * in 12 sessions. When it comes later than us, WatchOnce moves in front as for any other overlay. */
#define START_AFTER_MS 5000
#define START_ANYWAY_S 240.0f   /* the data event never came: this long after the game loaded */
static void StartHooks(HfMod* mod, const char* why);
static float g_clock;
static std::atomic<uint64_t> g_dataAt{0};   /* GetTickCount64 at the data event; the event may come on another thread */
static std::atomic<int> g_waitingToHook{0};
static void WaitToHook(HfMod* mod, float dt)
{
    g_clock += dt;
    uint64_t data = g_dataAt;
    if (data != 0 && GetTickCount64() - data >= START_AFTER_MS) StartHooks(mod, "the game's data is in and it is drawing");
    else if (data == 0 && g_clock >= START_ANYWAY_S) StartHooks(mod, "no word of the game's data for 240 s");
}

static void Tick(HfMod* mod, float dt, void* user)
{
    if (g_off || !(dt > 0.0f && dt < 5.0f)) return;
    if (g_waitingToHook) { WaitToHook(mod, dt); return; }
    if (!g_hooked) return;
    uint64_t p = g_nPresent, p1 = g_nPresent1, e = g_nEcl, d = g_nDraws;
    {
        static float sinceLook, starvedFor;
        static uint64_t framesAtLook, listsAtLook;
        if ((sinceLook += dt) >= 0.25f)
        {
            bool reached = p + p1 != framesAtLook, rendering = e != listsAtLook;
            starvedFor = reached ? 0.0f : rendering ? starvedFor + sinceLook : starvedFor;
            sinceLook = 0; framesAtLook = p + p1; listsAtLook = e;
            /* Present first; when that one is hooked in front, the frames may be back: Present1 waits for the next look */
            if (!WatchOnce(g_watched[0], reached, starvedFor >= 2.0f)) WatchOnce(g_watched[1], reached, starvedFor >= 2.0f);
            else starvedFor = 0.0f;
        }
    }
    bool layer = g_total.load() != 0;
    if (p + p1 != g_lastFrames)
    {
        g_lastFrames = p + p1; g_stallFor = 0;
        if (g_stallSaid) { g_stallSaid = false; g_announced = false; hf->log(g_mod, "frames reach the overlay again"); }
    }
    else if (layer) g_stallFor += dt;
    if (layer && g_stallFor >= STALL_SECONDS && !g_stallSaid)
    {
        g_stallSaid = true;
        hf->log(g_mod, "a layer is up but no Present has reached the overlay for %.0f s (totals: Present %llu, Present1 %llu, queue %llu, drawn %llu); hooks.tsv shows the chains",
            (double)g_stallFor, (unsigned long long)p, (unsigned long long)p1, (unsigned long long)e, (unsigned long long)d);
        Status("not drawing: the game's frames stopped reaching the overlay (see the log)");
    }
    if ((g_since += dt) < 10.0f) return;
    if (layer)
        hf->log(g_mod, "last %.0f s: Present +%llu, Present1 +%llu, queue +%llu, drawn +%llu", (double)g_since,
            (unsigned long long)(p - g_seenPresent), (unsigned long long)(p1 - g_seenPresent1), (unsigned long long)(e - g_seenEcl), (unsigned long long)(d - g_seenDraws));
    g_since = 0; g_seenPresent = p; g_seenPresent1 = p1; g_seenEcl = e; g_seenDraws = d;
}

/* Nothing here may touch D3D or DXGI: the game is still making its own device (see START_AFTER_MS). */
static void GameLoaded(HfMod* mod, HfEvent event, void* user)
{
    g_waitingToHook = 1;
    Status("waiting: the game is loading; the overlay hooks in once it is drawing");
}
static void DataReady(HfMod* mod, HfEvent event, void* user) { if (g_dataAt == 0) g_dataAt = GetTickCount64(); }

static void StartHooks(HfMod* mod, const char* why)
{
    g_waitingToHook = 0;
    hf->log(g_mod, "hooking the command queue and the swap chain now (%s, %.0f s after the game loaded)", why, (double)g_clock);
    Targets t;
    char failed[160];
    if (!FindTargets(&t, failed, sizeof failed)) { Fail(failed); return; }
    if (Hook(mod, t.ecl, (void*)EclDetour, (void**)&g_ecl) != 0) { Fail("could not hook the command queue (see the log)"); return; }
    if (Hook(mod, t.resize, (void*)ResizeDetour, (void**)&g_resize) != 0) { Fail("could not hook ResizeBuffers (see the log)"); return; }
    if (t.resize1 && Hook(mod, t.resize1, (void*)Resize1Detour, (void**)&g_resize1) != 0) { Fail("could not hook ResizeBuffers1 (see the log)"); return; }
    uint8_t beforePresent[8] = {0}, beforePresent1[8] = {0};
    if (Readable(t.present, 8)) memcpy(beforePresent, t.present, 8);
    if (t.present1 && Readable(t.present1, 8)) memcpy(beforePresent1, t.present1, 8);
    if (t.present1 && Hook(mod, t.present1, (void*)Present1Detour, (void**)&g_present1) != 0) { Fail("could not hook Present1 (see the log)"); return; }
    if (Hook(mod, t.present, (void*)PresentDetour, (void**)&g_present) != 0) { Fail("could not hook Present (see the log)"); return; }
    Watch(0, "Present", t.present, beforePresent, kPresentAgain, (void**)g_presentAgain);
    if (t.present1) Watch(1, "Present1", t.present1, beforePresent1, kPresent1Again, (void**)g_present1Again);
    g_hooked = 1;
    Status("ready: hooked the swap chain; draws when a mod asks (Refresh Operations' F6 prompt)");
}

static void SessionEnd(HfMod* mod, HfEvent event, void* user) { g_off = 1; }

HF_MOD_EXPORT int hellforge_mod_init(const HfApi* api, HfMod* mod)
{
    hf = api; g_mod = mod;
    if (api->version < 16 || api->size < offsetof(HfApi, set_status) + sizeof(void*)) { api->log(mod, "Cookie Overlay needs HellForge mod SDK 16"); return 1; }
    g_tls = TlsAlloc();
    g_tlsPresent = TlsAlloc();
    g_draw = (CoShape*)malloc(sizeof(CoShape) * CO_MAX_SHAPES * MAX_LAYERS);
    if (g_tls == TLS_OUT_OF_INDEXES || !g_draw) { api->log(mod, "Cookie Overlay: out of resources"); return 1; }
    for (int i = 0; i < 16; i++) g_queueTypes[i] = -1;
    api->log(mod, "Cookie Overlay %s (Dear ImGui %s)", VERSION, IMGUI_VERSION);
    api->on(mod, HF_EVENT_GAME_LOADED, GameLoaded, nullptr);
    api->on(mod, HF_EVENT_ENTITIES_READY, DataReady, nullptr);
    api->on(mod, HF_EVENT_SESSION_END, SessionEnd, nullptr);
    if (api->size >= offsetof(HfApi, on_game_thread) + sizeof(void*) && api->on_game_thread) api->on_game_thread(mod, Tick, nullptr);
    Status("waiting: starting");
    return 0;
}

/* Taken out while the game runs: the hooks stay for the session (HellForge's rule), so they only pass through.
 * (The SDK header declares only hellforge_mod_init, so C++ needs extern "C" here for the export's plain name.) */
extern "C" HF_MOD_EXPORT int hellforge_mod_unload(const HfApi* api, HfMod* mod, uint32_t reason)
{
    g_off = 1;
    return 0;
}
