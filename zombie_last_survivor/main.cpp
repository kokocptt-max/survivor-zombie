// ============================================================================
// ZOMBIE: LAST SURVIVOR — Tahap Pengembangan Pertama (Single-File C++ PSPSDK)
// Target: Sony PSP asli & Emulator PPSSPP (.PBP / .ISO)
// ============================================================================

#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <psprtc.h>
#include <psppower.h>
#include <pspgu.h>
#include <pspgum.h>
#include <psptypes.h>

#include <malloc.h>
#include <cmath>
#include <cstdint>
#include <cstdlib>

PSP_MODULE_INFO("ZombieLastSurvivor", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(12288);

namespace zls {

// ============================================================================
// 1. TIPE DASAR, MATEMATIKA & WARNA PSP (ABGR 8888)
// ============================================================================

constexpr float PI = 3.14159265358979323846f;
constexpr uint32_t PSP_SCR_WIDTH = 480;
constexpr uint32_t PSP_SCR_HEIGHT = 272;
constexpr uint32_t PSP_BUF_WIDTH = 512;
constexpr uint32_t MAX_WORLD_COLLIDERS = 256;

constexpr uint32_t rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (static_cast<uint32_t>(a) << 24) |
           (static_cast<uint32_t>(b) << 16) |
           (static_cast<uint32_t>(g) << 8)  |
           static_cast<uint32_t>(r);
}

inline float clampf(float v, float minVal, float maxVal) {
    if (v < minVal) return minVal;
    if (v > maxVal) return maxVal;
    return v;
}

struct Vec3 {
    float x;
    float y;
    float z;

    Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return Vec3(x + o.x, y + o.y, z + o.z); }
    Vec3 operator-(const Vec3& o) const { return Vec3(x - o.x, y - o.y, z - o.z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }

    Vec3& operator+=(const Vec3& o) {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }

    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }

    Vec3 normalized() const {
        float len = length();
        if (len > 0.00001f) {
            float inv = 1.0f / len;
            return Vec3(x * inv, y * inv, z * inv);
        }
        return Vec3(0.0f, 0.0f, 0.0f);
    }
};

static Vec3 crossVec(const Vec3& a, const Vec3& b) {
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

struct AABB {
    float minX, minY, minZ;
    float maxX, maxY, maxZ;

    bool intersects(const AABB& o) const {
        return (minX < o.maxX && maxX > o.minX) &&
               (minY < o.maxY && maxY > o.minY) &&
               (minZ < o.maxZ && maxZ > o.minZ);
    }
};

// ============================================================================
// 2. INISIALISASI PROGRAM PSP (CALLBACK TOMBOL HOME & RTC CLOCK)
// ============================================================================

static volatile int g_running = 1;

static int exitCallback(int /*arg1*/, int /*arg2*/, void* /*common*/) {
    g_running = 0;
    return 0;
}

static int callbackThread(SceSize /*args*/, void* /*argp*/) {
    int cbid = sceKernelCreateCallback("Exit Callback", exitCallback, nullptr);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}

static int setupCallbacks() {
    int thid = sceKernelCreateThread("update_thread", callbackThread, 0x11, 0xFA0, 0, nullptr);
    if (thid >= 0) {
        sceKernelStartThread(thid, 0, nullptr);
    }
    return thid;
}

static bool isRunning() {
    return g_running != 0;
}

class GameClock {
public:
    void init() {
        m_tickResolution = sceRtcGetTickResolution();
        if (m_tickResolution == 0) {
            m_tickResolution = 1000000;
        }
        sceRtcGetCurrentTick(&m_lastTick);
    }

    float tick() {
        uint64_t currentTick = 0;
        sceRtcGetCurrentTick(&currentTick);

        uint64_t deltaTicks = currentTick - m_lastTick;
        m_lastTick = currentTick;

        float dt = static_cast<float>(deltaTicks) / static_cast<float>(m_tickResolution);
        if (dt < 0.0001f) dt = 0.0001f;
        if (dt > 0.05f)   dt = 0.05f;
        return dt;
    }

private:
    uint64_t m_lastTick = 0;
    uint32_t m_tickResolution = 1000000;
};

// ============================================================================
// 3. ALOKATOR VRAM STATIS PSP (2 MB eDRAM)
// ============================================================================

static uint32_t g_staticVramOffset = 0;

static uint32_t getPixelSize(int psm) {
    switch (psm) {
        case GU_PSM_T4:
            return 0;
        case GU_PSM_5650:
        case GU_PSM_5551:
        case GU_PSM_4444:
        case GU_PSM_T16:
            return 2;
        case GU_PSM_8888:
        case GU_PSM_T32:
            return 4;
        default:
            return 4;
    }
}

static void* allocStaticVramBuffer(uint32_t width, uint32_t height, int psm) {
    uint32_t bytes = width * height * getPixelSize(psm);
    uint32_t alignedOffset = (g_staticVramOffset + 63u) & ~63u;
    g_staticVramOffset = alignedOffset + bytes;
    return reinterpret_cast<void*>(static_cast<uintptr_t>(alignedOffset));
}

// ============================================================================
// 4. SISTEM INPUT KONTROLER PSP (ANALOG + TOMBOL, 2 MODE KONTROL)
// ============================================================================

enum class ControlScheme {
    FaceLookAnalogMove = 0, // Default: Analog=jalan, Triangle/Cross/Square/Circle=lihat, L=lompat, R=lari
    AnalogLookDpadMove = 1  // Alternatif: D-Pad=jalan, Analog=lihat, Cross=lompat, R=lari
};

struct PlayerInputState {
    float moveX;
    float moveZ;
    float lookX;
    float lookY;
    bool jumpPressed;
    bool sprinting;
    bool resetPressed;
    ControlScheme scheme;
};

static float normalizeAnalogAxis(unsigned char raw, unsigned char deadzone) {
    int centered = static_cast<int>(raw) - 128;
    int absVal = (centered < 0) ? -centered : centered;
    if (absVal <= static_cast<int>(deadzone)) {
        return 0.0f;
    }
    float sign = (centered < 0) ? -1.0f : 1.0f;
    float range = 127.0f - static_cast<float>(deadzone);
    float mag = (static_cast<float>(absVal) - static_cast<float>(deadzone)) / range;
    if (mag > 1.0f) mag = 1.0f;
    return sign * mag;
}

class InputSystem {
public:
    void init() {
        sceCtrlSetSamplingCycle(0);
        sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
        m_prevButtons = 0;
        m_scheme = ControlScheme::FaceLookAnalogMove;
    }

    void update() {
        sceCtrlReadBufferPositive(&m_pad, 1);

        const unsigned int buttons = m_pad.Buttons;
        const unsigned int newlyPressed = buttons & (~m_prevButtons);
        m_prevButtons = buttons;

        if (newlyPressed & PSP_CTRL_SELECT) {
            m_scheme = (m_scheme == ControlScheme::FaceLookAnalogMove)
                           ? ControlScheme::AnalogLookDpadMove
                           : ControlScheme::FaceLookAnalogMove;
        }

        constexpr unsigned char ANALOG_DEADZONE = 22;
        const float analogX = normalizeAnalogAxis(m_pad.Lx, ANALOG_DEADZONE);
        const float analogY = -normalizeAnalogAxis(m_pad.Ly, ANALOG_DEADZONE);

        m_state.moveX = 0.0f;
        m_state.moveZ = 0.0f;
        m_state.lookX = 0.0f;
        m_state.lookY = 0.0f;
        m_state.jumpPressed = false;
        m_state.sprinting = (buttons & PSP_CTRL_RTRIGGER) != 0;
        m_state.resetPressed = (newlyPressed & PSP_CTRL_START) != 0;
        m_state.scheme = m_scheme;

        if (m_scheme == ControlScheme::FaceLookAnalogMove) {
            m_state.moveX = analogX;
            m_state.moveZ = analogY;

            if (buttons & PSP_CTRL_SQUARE)   m_state.lookX -= 1.0f;
            if (buttons & PSP_CTRL_CIRCLE)   m_state.lookX += 1.0f;
            if (buttons & PSP_CTRL_TRIANGLE) m_state.lookY += 1.0f;
            if (buttons & PSP_CTRL_CROSS)    m_state.lookY -= 1.0f;

            if (buttons & PSP_CTRL_LEFT)  m_state.lookX -= 0.75f;
            if (buttons & PSP_CTRL_RIGHT) m_state.lookX += 0.75f;

            m_state.jumpPressed = (newlyPressed & PSP_CTRL_LTRIGGER) != 0;
        } else {
            if (buttons & PSP_CTRL_LEFT)  m_state.moveX -= 1.0f;
            if (buttons & PSP_CTRL_RIGHT) m_state.moveX += 1.0f;
            if (buttons & PSP_CTRL_UP)    m_state.moveZ += 1.0f;
            if (buttons & PSP_CTRL_DOWN)  m_state.moveZ -= 1.0f;

            m_state.lookX = analogX;
            m_state.lookY = analogY;

            m_state.jumpPressed = (newlyPressed & PSP_CTRL_CROSS) != 0;
        }

        m_state.lookX = clampf(m_state.lookX, -1.0f, 1.0f);
        m_state.lookY = clampf(m_state.lookY, -1.0f, 1.0f);
    }

    const PlayerInputState& state() const { return m_state; }

private:
    SceCtrlData m_pad{};
    unsigned int m_prevButtons = 0;
    ControlScheme m_scheme = ControlScheme::FaceLookAnalogMove;
    PlayerInputState m_state{};
};

// ============================================================================
// 5. MESH BUILDER LOW-POLY (FORMAT HARDWARE PSP GE)
// ============================================================================

// Urutan field WAJIB sesuai GE PSP: GU_COLOR_8888 -> GU_NORMAL_32BITF -> GU_VERTEX_32BITF
struct Vertex3D {
    uint32_t color;
    float nx, ny, nz;
    float x, y, z;
};

class StaticMeshBuffer {
public:
    StaticMeshBuffer() = default;
    ~StaticMeshBuffer() {
        if (m_vertices) {
            std::free(m_vertices);
            m_vertices = nullptr;
        }
        m_count = 0;
        m_capacity = 0;
    }

    StaticMeshBuffer(const StaticMeshBuffer&) = delete;
    StaticMeshBuffer& operator=(const StaticMeshBuffer&) = delete;

    bool init(uint32_t maxVertices) {
        if (m_vertices) {
            std::free(m_vertices);
            m_vertices = nullptr;
        }
        m_count = 0;
        m_capacity = maxVertices;
        m_vertices = static_cast<Vertex3D*>(memalign(16, sizeof(Vertex3D) * maxVertices));
        return m_vertices != nullptr;
    }

    void addQuadCW(const Vec3& bl, const Vec3& tl, const Vec3& tr, const Vec3& br,
                   const Vec3& normal, uint32_t color) {
        addTriangle(bl, tl, tr, normal, color);
        addTriangle(bl, tr, br, normal, color);
    }

    void addBox(const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeBottom = false) {
        const float x0 = minPt.x, y0 = minPt.y, z0 = minPt.z;
        const float x1 = maxPt.x, y1 = maxPt.y, z1 = maxPt.z;

        addQuadCW(Vec3(x0, y0, z1), Vec3(x0, y1, z1), Vec3(x1, y1, z1), Vec3(x1, y0, z1),
                  Vec3(0.0f, 0.0f, 1.0f), color);
        addQuadCW(Vec3(x1, y0, z0), Vec3(x1, y1, z0), Vec3(x0, y1, z0), Vec3(x0, y0, z0),
                  Vec3(0.0f, 0.0f, -1.0f), color);
        addQuadCW(Vec3(x1, y0, z1), Vec3(x1, y1, z1), Vec3(x1, y1, z0), Vec3(x1, y0, z0),
                  Vec3(1.0f, 0.0f, 0.0f), color);
        addQuadCW(Vec3(x0, y0, z0), Vec3(x0, y1, z0), Vec3(x0, y1, z1), Vec3(x0, y0, z1),
                  Vec3(-1.0f, 0.0f, 0.0f), color);
        addQuadCW(Vec3(x0, y1, z1), Vec3(x0, y1, z0), Vec3(x1, y1, z0), Vec3(x1, y1, z1),
                  Vec3(0.0f, 1.0f, 0.0f), color);

        if (includeBottom) {
            addQuadCW(Vec3(x0, y0, z0), Vec3(x0, y0, z1), Vec3(x1, y0, z1), Vec3(x1, y0, z0),
                      Vec3(0.0f, -1.0f, 0.0f), color);
        }
    }

    void addPyramid(const Vec3& baseMin, const Vec3& baseMax, float apexY,
                    uint32_t color, bool includeBottom = false) {
        const float x0 = baseMin.x, y0 = baseMin.y, z0 = baseMin.z;
        const float x1 = baseMax.x, z1 = baseMax.z;
        const Vec3 apex((x0 + x1) * 0.5f, apexY, (z0 + z1) * 0.5f);

        const Vec3 c01(x0, y0, z1);
        const Vec3 c11(x1, y0, z1);
        const Vec3 c10(x1, y0, z0);
        const Vec3 c00(x0, y0, z0);

        auto addSlope = [&](const Vec3& bl, const Vec3& br) {
            Vec3 n = crossVec(br - bl, apex - bl).normalized();
            addTriangle(bl, apex, br, n, color);
        };

        addSlope(c01, c11);
        addSlope(c11, c10);
        addSlope(c10, c00);
        addSlope(c00, c01);

        if (includeBottom) {
            addQuadCW(c00, c01, c11, c10, Vec3(0.0f, -1.0f, 0.0f), color);
        }
    }

    void flushToHardware() {
        sceKernelDcacheWritebackAll();
    }

    const Vertex3D* vertices() const { return m_vertices; }
    uint32_t vertexCount() const { return m_count; }

private:
    void addTriangle(const Vec3& a, const Vec3& b, const Vec3& c,
                     const Vec3& normal, uint32_t color) {
        if (!m_vertices || (m_count + 3) > m_capacity) {
            return;
        }
        m_vertices[m_count++] = Vertex3D{ color, normal.x, normal.y, normal.z, a.x, a.y, a.z };
        m_vertices[m_count++] = Vertex3D{ color, normal.x, normal.y, normal.z, b.x, b.y, b.z };
        m_vertices[m_count++] = Vertex3D{ color, normal.x, normal.y, normal.z, c.x, c.y, c.z };
    }

    Vertex3D* m_vertices = nullptr;
    uint32_t m_count = 0;
    uint32_t m_capacity = 0;
};

// ============================================================================
// 6. KAMERA FIRST-PERSON (YAW / PITCH + sceGumLookAt)
// ============================================================================

class CameraFPS {
public:
    void setPosition(const Vec3& eyePos) {
        m_position = eyePos;
    }

    void setAngles(float yawRad, float pitchRad) {
        m_yaw = yawRad;
        constexpr float MAX_PITCH = 80.0f * (PI / 180.0f);
        m_pitch = clampf(pitchRad, -MAX_PITCH, MAX_PITCH);
    }

    void rotate(float deltaYaw, float deltaPitch) {
        setAngles(m_yaw + deltaYaw, m_pitch + deltaPitch);
    }

    Vec3 forward() const {
        const float cosPitch = std::cos(m_pitch);
        return Vec3(
            std::sin(m_yaw) * cosPitch,
            std::sin(m_pitch),
            -std::cos(m_yaw) * cosPitch
        );
    }

    Vec3 forwardXZ() const {
        return Vec3(std::sin(m_yaw), 0.0f, -std::cos(m_yaw));
    }

    Vec3 rightXZ() const {
        return Vec3(std::cos(m_yaw), 0.0f, std::sin(m_yaw));
    }

    void applyViewMatrix() const {
        const Vec3 fwd = forward();
        ScePspFVector3 eye    = { m_position.x, m_position.y, m_position.z };
        ScePspFVector3 center = { m_position.x + fwd.x, m_position.y + fwd.y, m_position.z + fwd.z };
        ScePspFVector3 up     = { 0.0f, 1.0f, 0.0f };
        sceGumLookAt(&eye, &center, &up);
    }

    float yaw() const { return m_yaw; }

private:
    Vec3 m_position{ 0.0f, 1.6f, 0.0f };
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
};

// ============================================================================
// 7. RENDERER 3D PSP GU / GUM + HUD 2D RINGAN
// ============================================================================

static unsigned int __attribute__((aligned(16))) g_displayList[131072];

struct Vertex2D {
    uint32_t color;
    float x, y, z;
};

static void pushRect2D(Vertex2D* out, int& count, float x, float y, float w, float h, uint32_t color) {
    out[count++] = Vertex2D{ color, x,     y,     0.0f };
    out[count++] = Vertex2D{ color, x + w, y,     0.0f };
    out[count++] = Vertex2D{ color, x + w, y + h, 0.0f };

    out[count++] = Vertex2D{ color, x,     y,     0.0f };
    out[count++] = Vertex2D{ color, x + w, y + h, 0.0f };
    out[count++] = Vertex2D{ color, x,     y + h, 0.0f };
}

class Renderer3D {
public:
    void init() {
        void* fbp0 = allocStaticVramBuffer(PSP_BUF_WIDTH, PSP_SCR_HEIGHT, GU_PSM_8888);
        void* fbp1 = allocStaticVramBuffer(PSP_BUF_WIDTH, PSP_SCR_HEIGHT, GU_PSM_8888);
        void* zbp  = allocStaticVramBuffer(PSP_BUF_WIDTH, PSP_SCR_HEIGHT, GU_PSM_4444);

        sceGuInit();

        sceGuStart(GU_DIRECT, g_displayList);
        sceGuDrawBuffer(GU_PSM_8888, fbp0, PSP_BUF_WIDTH);
        sceGuDispBuffer(PSP_SCR_WIDTH, PSP_SCR_HEIGHT, fbp1, PSP_BUF_WIDTH);
        sceGuDepthBuffer(zbp, PSP_BUF_WIDTH);

        sceGuOffset(2048 - (PSP_SCR_WIDTH / 2), 2048 - (PSP_SCR_HEIGHT / 2));
        sceGuViewport(2048, 2048, PSP_SCR_WIDTH, PSP_SCR_HEIGHT);
        sceGuDepthRange(65535, 0);
        sceGuScissor(0, 0, PSP_SCR_WIDTH, PSP_SCR_HEIGHT);
        sceGuEnable(GU_SCISSOR_TEST);

        sceGuDepthFunc(GU_GEQUAL);
        sceGuEnable(GU_DEPTH_TEST);
        sceGuFrontFace(GU_CW);
        sceGuShadeModel(GU_SMOOTH);
        sceGuEnable(GU_CULL_FACE);
        sceGuEnable(GU_CLIP_PLANES);

        sceGuEnable(GU_LIGHTING);
        sceGuEnable(GU_LIGHT0);
        sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
        sceGuAmbient(rgba8(95, 98, 92, 255));

        ScePspFVector3 sunDir = { 0.45f, 0.85f, 0.30f };
        sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE, &sunDir);
        sceGuLightColor(0, GU_DIFFUSE, rgba8(235, 225, 205, 255));

        sceGuEnable(GU_FOG);
        sceGuFog(32.0f, 92.0f, rgba8(138, 152, 158, 255));

        sceGuFinish();
        sceGuSync(GU_SYNC_FINISH, GU_SYNC_WAIT);

        sceDisplayWaitVblankStart();
        sceGuDisplay(GU_TRUE);
    }

    void shutdown() {
        sceGuTerm();
    }

    void beginFrame(const CameraFPS& camera) {
        sceGuStart(GU_DIRECT, g_displayList);

        sceGuClearColor(rgba8(138, 152, 158, 255));
        sceGuClearDepth(0);
        sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

        sceGuEnable(GU_DEPTH_TEST);
        sceGuEnable(GU_CULL_FACE);
        sceGuEnable(GU_LIGHTING);
        sceGuEnable(GU_LIGHT0);
        sceGuEnable(GU_FOG);

        sceGumMatrixMode(GU_PROJECTION);
        sceGumLoadIdentity();
        sceGumPerspective(62.0f, 16.0f / 9.0f, 0.25f, 110.0f);

        sceGumMatrixMode(GU_VIEW);
        sceGumLoadIdentity();
        camera.applyViewMatrix();

        sceGumMatrixMode(GU_MODEL);
        sceGumLoadIdentity();

        ScePspFVector3 sunDir = { 0.45f, 0.85f, 0.30f };
        sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE, &sunDir);
    }

    void drawStaticMesh(const StaticMeshBuffer& mesh) {
        if (mesh.vertexCount() == 0 || !mesh.vertices()) {
            return;
        }
        sceGumDrawArray(
            GU_TRIANGLES,
            GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
            static_cast<int>(mesh.vertexCount()),
            nullptr,
            mesh.vertices()
        );
    }

    void drawHudOverlay(const CameraFPS& camera, bool isGrounded,
                        bool isSprinting, ControlScheme scheme) {
        sceGuDisable(GU_LIGHTING);
        sceGuDisable(GU_DEPTH_TEST);
        sceGuDisable(GU_CULL_FACE);
        sceGuDisable(GU_FOG);

        Vertex2D* verts = static_cast<Vertex2D*>(sceGuGetMemory(sizeof(Vertex2D) * 120));
        int count = 0;

        // Crosshair
        const float cx = 240.0f;
        const float cy = 136.0f;
        const uint32_t crossColor = isSprinting ? rgba8(255, 210, 120, 220) : rgba8(240, 245, 240, 210);
        pushRect2D(verts, count, cx - 6.0f, cy - 1.0f, 4.0f, 2.0f, crossColor);
        pushRect2D(verts, count, cx + 2.0f, cy - 1.0f, 4.0f, 2.0f, crossColor);
        pushRect2D(verts, count, cx - 1.0f, cy - 6.0f, 2.0f, 4.0f, crossColor);
        pushRect2D(verts, count, cx - 1.0f, cy + 2.0f, 2.0f, 4.0f, crossColor);

        // Kompas arah Utara (-Z)
        const float compW = 140.0f;
        const float compX = (PSP_SCR_WIDTH - compW) * 0.5f;
        const float compY = 10.0f;
        pushRect2D(verts, count, compX, compY, compW, 8.0f, rgba8(20, 24, 24, 170));

        float normYaw = std::fmod(camera.yaw(), 2.0f * PI);
        if (normYaw > PI)  normYaw -= 2.0f * PI;
        if (normYaw < -PI) normYaw += 2.0f * PI;
        float northOffset = (-normYaw / PI) * (compW * 0.45f);
        pushRect2D(verts, count, cx + northOffset - 2.0f, compY + 1.0f, 4.0f, 6.0f, rgba8(215, 70, 55, 255));
        pushRect2D(verts, count, cx - 0.5f, compY - 2.0f, 1.0f, 12.0f, rgba8(220, 225, 220, 200));

        // Indikator menapak tanah & kecepatan lari
        const uint32_t groundColor = isGrounded ? rgba8(90, 200, 110, 220) : rgba8(230, 175, 65, 220);
        pushRect2D(verts, count, 14.0f, 250.0f, 10.0f, 10.0f, groundColor);

        const float speedFill = isSprinting ? 48.0f : 24.0f;
        pushRect2D(verts, count, 30.0f, 252.0f, 52.0f, 6.0f, rgba8(20, 24, 24, 180));
        pushRect2D(verts, count, 32.0f, 253.0f, speedFill, 4.0f,
                   isSprinting ? rgba8(235, 160, 55, 240) : rgba8(130, 195, 145, 230));

        // Indikator mode kontrol (SELECT): biru = Mode 1, ungu = Mode 2
        const uint32_t schemeColor = (scheme == ControlScheme::FaceLookAnalogMove)
                                         ? rgba8(85, 165, 230, 230)
                                         : rgba8(195, 110, 225, 230);
        pushRect2D(verts, count, 456.0f, 250.0f, 10.0f, 10.0f, schemeColor);

        sceGuDrawArray(
            GU_TRIANGLES,
            GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
            count,
            nullptr,
            verts
        );
    }

    void endFrame() {
        sceGuFinish();
        sceGuSync(GU_SYNC_FINISH, GU_SYNC_WAIT);

        sceDisplayWaitVblankStart();
        sceGuSwapBuffers();
    }
};

// ============================================================================
// 8. SISTEM TABRAKAN OBJEK (AABB WALL-SLIDING)
// ============================================================================

class CollisionWorld {
public:
    void clear() { m_count = 0; }

    bool addBoxCollider(const AABB& box) {
        if (m_count >= MAX_WORLD_COLLIDERS) {
            return false;
        }
        m_colliders[m_count++] = box;
        return true;
    }

    bool addBoxCollider(const Vec3& minPt, const Vec3& maxPt) {
        return addBoxCollider(AABB{ minPt.x, minPt.y, minPt.z, maxPt.x, maxPt.y, maxPt.z });
    }

    void moveAndSlide(Vec3& feetPos, Vec3& velocity, float radius, float height,
                      float dt, bool& outGrounded) const {
        constexpr float EPS = 0.001f;

        // Sumbu X
        float dx = velocity.x * dt;
        if (dx != 0.0f) {
            feetPos.x += dx;
            AABB box = makeEntityBox(feetPos, radius, height);
            for (uint32_t i = 0; i < m_count; ++i) {
                const AABB& c = m_colliders[i];
                if (box.intersects(c)) {
                    feetPos.x = (dx > 0.0f) ? (c.minX - radius - EPS) : (c.maxX + radius + EPS);
                    velocity.x = 0.0f;
                    box = makeEntityBox(feetPos, radius, height);
                }
            }
        }

        // Sumbu Z
        float dz = velocity.z * dt;
        if (dz != 0.0f) {
            feetPos.z += dz;
            AABB box = makeEntityBox(feetPos, radius, height);
            for (uint32_t i = 0; i < m_count; ++i) {
                const AABB& c = m_colliders[i];
                if (box.intersects(c)) {
                    feetPos.z = (dz > 0.0f) ? (c.minZ - radius - EPS) : (c.maxZ + radius + EPS);
                    velocity.z = 0.0f;
                    box = makeEntityBox(feetPos, radius, height);
                }
            }
        }

        // Sumbu Y
        outGrounded = false;
        float dy = velocity.y * dt;
        feetPos.y += dy;

        if (feetPos.y <= 0.0f) {
            feetPos.y = 0.0f;
            if (velocity.y < 0.0f) {
                velocity.y = 0.0f;
            }
            outGrounded = true;
        }

        AABB box = makeEntityBox(feetPos, radius, height);
        for (uint32_t i = 0; i < m_count; ++i) {
            const AABB& c = m_colliders[i];
            if (box.intersects(c)) {
                if (dy <= 0.0f) {
                    feetPos.y = c.maxY;
                    velocity.y = 0.0f;
                    outGrounded = true;
                } else {
                    feetPos.y = c.minY - height - EPS;
                    velocity.y = 0.0f;
                }
                box = makeEntityBox(feetPos, radius, height);
            }
        }
    }

private:
    AABB makeEntityBox(const Vec3& feetPos, float radius, float height) const {
        return AABB{
            feetPos.x - radius,
            feetPos.y,
            feetPos.z - radius,
            feetPos.x + radius,
            feetPos.y + height,
            feetPos.z + radius
        };
    }

    AABB m_colliders[MAX_WORLD_COLLIDERS]{};
    uint32_t m_count = 0;
};

// ============================================================================
// 9. KARAKTER FIRST-PERSON & SISTEM PERGERAKAN
// ============================================================================

class Player {
public:
    void spawn(const Vec3& feetPos, float yawRad = 0.0f) {
        m_spawnPos = feetPos;
        m_spawnYaw = yawRad;
        m_position = feetPos;
        m_velocity = Vec3(0.0f, 0.0f, 0.0f);
        m_bobTimer = 0.0f;
        m_grounded = false;
        m_sprinting = false;

        m_camera.setAngles(yawRad, 0.0f);
        m_camera.setPosition(Vec3(feetPos.x, feetPos.y + EYE_HEIGHT, feetPos.z));
    }

    void update(const PlayerInputState& input, const CollisionWorld& world, float dt) {
        if (input.resetPressed) {
            spawn(m_spawnPos, m_spawnYaw);
            return;
        }

        m_camera.rotate(
            input.lookX * LOOK_YAW_SPEED * dt,
            input.lookY * LOOK_PITCH_SPEED * dt
        );

        Vec3 fwd = m_camera.forwardXZ();
        Vec3 rgt = m_camera.rightXZ();

        Vec3 wishDir(
            fwd.x * input.moveZ + rgt.x * input.moveX,
            0.0f,
            fwd.z * input.moveZ + rgt.z * input.moveX
        );

        float wishLen = wishDir.length();
        if (wishLen > 1.0f) {
            wishDir = wishDir * (1.0f / wishLen);
            wishLen = 1.0f;
        }

        const bool hasMoveInput = (wishLen > 0.05f);
        m_sprinting = input.sprinting && hasMoveInput && (input.moveZ > 0.1f);
        const float targetSpeed = m_sprinting ? SPRINT_SPEED : WALK_SPEED;

        const float targetVx = wishDir.x * targetSpeed;
        const float targetVz = wishDir.z * targetSpeed;

        const float accel = m_grounded ? 14.0f : 4.5f;
        const float blend = clampf(accel * dt, 0.0f, 1.0f);
        m_velocity.x += (targetVx - m_velocity.x) * blend;
        m_velocity.z += (targetVz - m_velocity.z) * blend;

        if (input.jumpPressed && m_grounded) {
            m_velocity.y = JUMP_SPEED;
            m_grounded = false;
        }
        m_velocity.y -= GRAVITY * dt;

        world.moveAndSlide(m_position, m_velocity, RADIUS, HEIGHT, dt, m_grounded);

        float horizSpeed = std::sqrt(m_velocity.x * m_velocity.x + m_velocity.z * m_velocity.z);
        float bobOffsetY = 0.0f;
        if (m_grounded && horizSpeed > 0.4f) {
            float bobFreq = m_sprinting ? 13.5f : 9.5f;
            float bobAmp  = m_sprinting ? 0.055f : 0.032f;
            m_bobTimer += dt * bobFreq;
            bobOffsetY = std::sin(m_bobTimer) * bobAmp;
        } else {
            m_bobTimer = 0.0f;
        }

        m_camera.setPosition(Vec3(
            m_position.x,
            m_position.y + EYE_HEIGHT + bobOffsetY,
            m_position.z
        ));
    }

    const CameraFPS& camera() const { return m_camera; }
    bool isGrounded() const { return m_grounded; }
    bool isSprinting() const { return m_sprinting; }

private:
    Vec3 m_position{ 0.0f, 0.0f, 0.0f };
    Vec3 m_velocity{ 0.0f, 0.0f, 0.0f };
    CameraFPS m_camera{};

    Vec3 m_spawnPos{ 0.0f, 0.0f, 16.0f };
    float m_spawnYaw = 0.0f;

    float m_bobTimer = 0.0f;
    bool m_grounded = false;
    bool m_sprinting = false;

    static constexpr float RADIUS = 0.42f;
    static constexpr float HEIGHT = 1.75f;
    static constexpr float EYE_HEIGHT = 1.58f;
    static constexpr float WALK_SPEED = 4.6f;
    static constexpr float SPRINT_SPEED = 7.4f;
    static constexpr float JUMP_SPEED = 7.2f;
    static constexpr float GRAVITY = 20.0f;
    static constexpr float LOOK_YAW_SPEED = 2.35f;
    static constexpr float LOOK_PITCH_SPEED = 1.75f;
};

// ============================================================================
// 10. LINGKUNGAN 3D SEDERHANA (POS PENGINTAIAN & KABIN TERBENGKALAI)
// ============================================================================

class World {
public:
    bool init() {
        if (!m_mesh.init(10000)) {
            return false;
        }
        m_collision.clear();

        buildGround();
        buildPerimeterFences();
        buildAbandonedCabin(-8.0f, -6.0f);
        buildWatchtowerPlatform(11.0f, -8.0f);
        buildSupplyCrates();
        buildTreesAndRocks();

        m_mesh.flushToHardware();
        return true;
    }

    const StaticMeshBuffer& staticMesh() const { return m_mesh; }
    const CollisionWorld& collision() const { return m_collision; }
    Vec3 playerSpawnPoint() const { return Vec3(0.0f, 0.0f, 16.0f); }

private:
    void addSolidBox(const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeBottom = false) {
        m_mesh.addBox(minPt, maxPt, color, includeBottom);
        m_collision.addBoxCollider(minPt, maxPt);
    }

    void buildGround() {
        constexpr int GRID_HALF = 8;
        constexpr float TILE_SIZE = 5.0f;

        for (int gz = -GRID_HALF; gz < GRID_HALF; ++gz) {
            for (int gx = -GRID_HALF; gx < GRID_HALF; ++gx) {
                const float x0 = static_cast<float>(gx) * TILE_SIZE;
                const float z0 = static_cast<float>(gz) * TILE_SIZE;
                const float x1 = x0 + TILE_SIZE;
                const float z1 = z0 + TILE_SIZE;

                const bool isPath = (gx >= -1 && gx <= 0 && gz >= -2 && gz <= 4);
                const bool checker = ((gx + gz) & 1) != 0;

                uint32_t col = isPath
                    ? (checker ? rgba8(108, 92, 72) : rgba8(98, 84, 66))
                    : (checker ? rgba8(64, 92, 52) : rgba8(56, 82, 46));

                m_mesh.addQuadCW(
                    Vec3(x0, 0.0f, z1), Vec3(x0, 0.0f, z0),
                    Vec3(x1, 0.0f, z0), Vec3(x1, 0.0f, z1),
                    Vec3(0.0f, 1.0f, 0.0f), col
                );
            }
        }
    }

    void buildPerimeterFences() {
        constexpr float BOUND = 36.0f;
        const uint32_t postColor = rgba8(88, 62, 42);
        const uint32_t railColor = rgba8(105, 76, 52);

        for (float p = -BOUND; p <= BOUND; p += 6.0f) {
            addSolidBox(Vec3(p - 0.2f, 0.0f, -BOUND - 0.2f), Vec3(p + 0.2f, 1.8f, -BOUND + 0.2f), postColor);
            addSolidBox(Vec3(p - 0.2f, 0.0f,  BOUND - 0.2f), Vec3(p + 0.2f, 1.8f,  BOUND + 0.2f), postColor);
            addSolidBox(Vec3(-BOUND - 0.2f, 0.0f, p - 0.2f), Vec3(-BOUND + 0.2f, 1.8f, p + 0.2f), postColor);
            addSolidBox(Vec3( BOUND - 0.2f, 0.0f, p - 0.2f), Vec3( BOUND + 0.2f, 1.8f, p + 0.2f), postColor);
        }

        addSolidBox(Vec3(-BOUND, 0.85f, -BOUND - 0.12f), Vec3(BOUND, 1.35f, -BOUND + 0.12f), railColor);
        addSolidBox(Vec3(-BOUND, 0.85f,  BOUND - 0.12f), Vec3(BOUND, 1.35f,  BOUND + 0.12f), railColor);
        addSolidBox(Vec3(-BOUND - 0.12f, 0.85f, -BOUND), Vec3(-BOUND + 0.12f, 1.35f, BOUND), railColor);
        addSolidBox(Vec3( BOUND - 0.12f, 0.85f, -BOUND), Vec3( BOUND + 0.12f, 1.35f, BOUND), railColor);
    }

    void buildAbandonedCabin(float cx, float cz) {
        const float halfW = 4.0f, halfD = 3.5f, wallH = 3.0f, thick = 0.35f;
        const uint32_t floorCol = rgba8(92, 70, 48);
        const uint32_t wallCol  = rgba8(126, 90, 58);
        const uint32_t trimCol  = rgba8(82, 56, 36);
        const uint32_t roofCol  = rgba8(74, 46, 36);

        addSolidBox(Vec3(cx - halfW, 0.0f, cz - halfD), Vec3(cx + halfW, 0.16f, cz + halfD), floorCol);
        addSolidBox(Vec3(cx - halfW, 0.16f, cz - halfD), Vec3(cx + halfW, wallH, cz - halfD + thick), wallCol);
        addSolidBox(Vec3(cx - halfW, 0.16f, cz - halfD + thick), Vec3(cx - halfW + thick, wallH, cz + halfD - thick), wallCol);
        addSolidBox(Vec3(cx + halfW - thick, 0.16f, cz - halfD + thick), Vec3(cx + halfW, wallH, cz + halfD - thick), wallCol);
        addSolidBox(Vec3(cx - halfW, 0.16f, cz + halfD - thick), Vec3(cx - 1.1f, wallH, cz + halfD), wallCol);
        addSolidBox(Vec3(cx + 1.1f, 0.16f, cz + halfD - thick), Vec3(cx + halfW, wallH, cz + halfD), wallCol);
        addSolidBox(Vec3(cx - 1.1f, 2.35f, cz + halfD - thick), Vec3(cx + 1.1f, wallH, cz + halfD), trimCol);
        addSolidBox(Vec3(cx - 2.6f, 0.16f, cz - 2.4f), Vec3(cx - 0.8f, 0.95f, cz - 1.2f), trimCol);

        m_mesh.addPyramid(
            Vec3(cx - halfW - 0.45f, wallH, cz - halfD - 0.45f),
            Vec3(cx + halfW + 0.45f, wallH, cz + halfD + 0.45f),
            wallH + 2.0f, roofCol, true
        );
    }

    void buildWatchtowerPlatform(float cx, float cz) {
        const uint32_t concreteCol = rgba8(118, 120, 116);
        const uint32_t darkConcCol = rgba8(92, 95, 92);
        const uint32_t woodCol     = rgba8(122, 88, 54);
        const uint32_t pillarCol   = rgba8(78, 56, 38);

        addSolidBox(Vec3(cx - 3.0f, 0.0f, cz - 3.0f), Vec3(cx + 3.0f, 0.45f, cz + 3.0f), concreteCol);
        addSolidBox(Vec3(cx - 2.2f, 0.45f, cz + 1.4f), Vec3(cx - 0.4f, 1.05f, cz + 2.8f), darkConcCol);
        addSolidBox(Vec3(cx - 2.2f, 0.45f, cz - 0.4f), Vec3(cx - 0.4f, 1.65f, cz + 1.3f), darkConcCol);
        addSolidBox(Vec3(cx - 0.3f, 0.45f, cz - 2.4f), Vec3(cx + 2.4f, 2.15f, cz + 2.2f), woodCol);

        addSolidBox(Vec3(cx + 2.0f, 2.15f, cz - 2.3f), Vec3(cx + 2.35f, 4.4f, cz - 1.95f), pillarCol);
        addSolidBox(Vec3(cx + 2.0f, 2.15f, cz + 1.85f), Vec3(cx + 2.35f, 4.4f, cz + 2.2f), pillarCol);
        addSolidBox(Vec3(cx - 0.25f, 2.15f, cz - 2.3f), Vec3(cx + 0.1f, 4.4f, cz - 1.95f), pillarCol);
        addSolidBox(Vec3(cx - 0.25f, 2.15f, cz + 1.85f), Vec3(cx + 0.1f, 4.4f, cz + 2.2f), pillarCol);

        m_mesh.addPyramid(
            Vec3(cx - 0.6f, 4.4f, cz - 2.6f),
            Vec3(cx + 2.7f, 4.4f, cz + 2.5f),
            5.8f, rgba8(68, 72, 62), true
        );
    }

    void buildSupplyCrates() {
        const uint32_t crateWood = rgba8(148, 108, 62);
        const uint32_t crateDark = rgba8(116, 84, 48);
        const uint32_t barrelCol = rgba8(130, 52, 44);

        addSolidBox(Vec3(3.2f, 0.0f, 8.0f), Vec3(4.5f, 1.0f, 9.3f), crateWood);
        addSolidBox(Vec3(4.7f, 0.0f, 8.2f), Vec3(5.8f, 0.85f, 9.3f), crateDark);
        addSolidBox(Vec3(3.5f, 1.0f, 8.2f), Vec3(4.4f, 1.85f, 9.1f), crateDark);

        addSolidBox(Vec3(-2.8f, 0.0f, 5.2f), Vec3(-0.6f, 1.05f, 6.0f), rgba8(122, 124, 120));
        addSolidBox(Vec3(1.2f, 0.0f, 3.0f), Vec3(3.4f, 1.05f, 3.8f), rgba8(115, 117, 113));

        addSolidBox(Vec3(-3.0f, 0.0f, -1.8f), Vec3(-2.1f, 1.15f, -0.9f), barrelCol);
        addSolidBox(Vec3(-1.9f, 0.0f, -2.0f), Vec3(-0.9f, 0.95f, -1.0f), crateWood);
        addSolidBox(Vec3(6.5f, 0.0f, -2.0f), Vec3(7.8f, 1.05f, -0.7f), crateWood);
    }

    void buildTreesAndRocks() {
        struct TreeSpot { float x, z, scale; };
        const TreeSpot trees[] = {
            { -18.0f, -16.0f, 1.15f }, { -24.0f,  -4.0f, 1.00f },
            { -20.0f,  10.0f, 1.25f }, { -16.0f,  22.0f, 0.95f },
            {  -6.0f, -22.0f, 1.10f }, {   5.0f, -24.0f, 1.30f },
            {  20.0f, -20.0f, 1.05f }, {  24.0f,  -5.0f, 1.20f },
            {  22.0f,  12.0f, 1.00f }, {  14.0f,  24.0f, 1.15f },
            { -28.0f, -26.0f, 1.25f }, {  28.0f,  24.0f, 1.10f },
            { -28.0f,  25.0f, 1.05f }, {  28.0f, -26.0f, 1.20f }
        };

        const uint32_t trunkCol = rgba8(84, 58, 38);
        const uint32_t leafLow  = rgba8(42, 76, 40);
        const uint32_t leafHigh = rgba8(52, 92, 48);

        for (const auto& t : trees) {
            const float r = 0.35f * t.scale;
            const float trunkH = 2.6f * t.scale;

            addSolidBox(Vec3(t.x - r, 0.0f, t.z - r), Vec3(t.x + r, trunkH, t.z + r), trunkCol);

            const float w1 = 1.9f * t.scale;
            m_mesh.addPyramid(
                Vec3(t.x - w1, trunkH - 0.3f, t.z - w1),
                Vec3(t.x + w1, trunkH - 0.3f, t.z + w1),
                trunkH + 2.6f * t.scale, leafLow, true
            );

            const float w2 = 1.4f * t.scale;
            m_mesh.addPyramid(
                Vec3(t.x - w2, trunkH + 1.4f * t.scale, t.z - w2),
                Vec3(t.x + w2, trunkH + 1.4f * t.scale, t.z + w2),
                trunkH + 4.0f * t.scale, leafHigh, true
            );
        }

        const uint32_t rockCol1 = rgba8(96, 98, 94);
        const uint32_t rockCol2 = rgba8(82, 84, 80);
        addSolidBox(Vec3(-13.0f, 0.0f, 13.0f), Vec3(-10.5f, 1.3f, 15.2f), rockCol1);
        addSolidBox(Vec3(-12.2f, 1.3f, 13.5f), Vec3(-11.0f, 1.9f, 14.7f), rockCol2);
        addSolidBox(Vec3(13.5f, 0.0f, 14.0f), Vec3(16.2f, 1.5f, 16.5f), rockCol1);
        addSolidBox(Vec3(16.5f, 0.0f, 2.0f),  Vec3(18.6f, 1.1f, 4.2f), rockCol2);
        addSolidBox(Vec3(-18.5f, 0.0f, 1.0f), Vec3(-16.2f, 1.4f, 3.5f), rockCol1);
    }

    StaticMeshBuffer m_mesh{};
    CollisionWorld m_collision{};
};

} // namespace zls

// ============================================================================
// 11. ENTRY POINT UTAMA PSP
// ============================================================================

int main() {
    scePowerSetClockFrequency(333, 333, 166);

    zls::setupCallbacks();

    zls::InputSystem input;
    input.init();

    zls::Renderer3D renderer;
    renderer.init();

    zls::World world;
    if (!world.init()) {
        renderer.shutdown();
        sceKernelExitGame();
        return 1;
    }

    zls::Player player;
    player.spawn(world.playerSpawnPoint(), 0.0f);

    zls::GameClock clock;
    clock.init();

    while (zls::isRunning()) {
        const float dt = clock.tick();

        input.update();
        player.update(input.state(), world.collision(), dt);

        renderer.beginFrame(player.camera());
        renderer.drawStaticMesh(world.staticMesh());
        renderer.drawHudOverlay(
            player.camera(),
            player.isGrounded(),
            player.isSprinting(),
            input.state().scheme
        );
        renderer.endFrame();
    }

    renderer.shutdown();
    sceKernelExitGame();
    return 0;
}
