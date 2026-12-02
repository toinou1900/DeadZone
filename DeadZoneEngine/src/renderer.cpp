#include "renderer.h"

// Shaders integres au binaire (generes par shaderc pendant le build, voir CMakeLists.txt).
// On desactive les formats qu'on ne compile pas, pour que le macro BGFX_EMBEDDED_SHADER
// ne cherche pas des symboles inexistants.
#if !defined(_WIN32)
#   define BGFX_PLATFORM_SUPPORTS_DXBC 0
#endif
#define BGFX_PLATFORM_SUPPORTS_DXIL 0 // Direct3D 12 : pas encore (necessite dxcompiler.dll)
#define BGFX_PLATFORM_SUPPORTS_ESSL 0
#define BGFX_PLATFORM_SUPPORTS_WGSL 0
#include <bgfx/embedded_shader.h>

#include "spirv/vs_cube.sc.bin.h"
#include "spirv/fs_cube.sc.bin.h"
#include "spirv/vs_mesh.sc.bin.h"
#include "spirv/fs_mesh.sc.bin.h"
#include "glsl/vs_cube.sc.bin.h"
#include "glsl/fs_cube.sc.bin.h"
#include "glsl/vs_mesh.sc.bin.h"
#include "glsl/fs_mesh.sc.bin.h"
#if defined(_WIN32)
#   include "dxbc/vs_cube.sc.bin.h"
#   include "dxbc/fs_cube.sc.bin.h"
#   include "dxbc/vs_mesh.sc.bin.h"
#   include "dxbc/fs_mesh.sc.bin.h"
#endif

#include <bx/math.h>

#include "camera.h"
#include "model.h"
#include "texture.h"
#include "window.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>

namespace {

const bgfx::ViewId kMainView = 0;
const bgfx::ViewId kUiView   = 1; // 2D (viseur), dessinee apres la 3D

const bgfx::EmbeddedShader kEmbeddedShaders[] = {
    BGFX_EMBEDDED_SHADER(vs_cube),
    BGFX_EMBEDDED_SHADER(fs_cube),
    BGFX_EMBEDDED_SHADER(vs_mesh),
    BGFX_EMBEDDED_SHADER(fs_mesh),
    BGFX_EMBEDDED_SHADER_END()
};

bgfx::ProgramHandle loadProgram(const char* vsName, const char* fsName) {
    const bgfx::RendererType::Enum type = bgfx::getRendererType();
    bgfx::ShaderHandle vsh = bgfx::createEmbeddedShader(kEmbeddedShaders, type, vsName);
    bgfx::ShaderHandle fsh = bgfx::createEmbeddedShader(kEmbeddedShaders, type, fsName);
    return bgfx::createProgram(vsh, fsh, true /* detruit les shaders avec le programme */);
}

// ---- Cube de test
struct PosColorVertex {
    float    x, y, z;
    uint32_t abgr;
};

const PosColorVertex kCubeVertices[] = {
    {-1.0f,  1.0f,  1.0f, 0xff000000},
    { 1.0f,  1.0f,  1.0f, 0xff0000ff},
    {-1.0f, -1.0f,  1.0f, 0xff00ff00},
    { 1.0f, -1.0f,  1.0f, 0xff00ffff},
    {-1.0f,  1.0f, -1.0f, 0xffff0000},
    { 1.0f,  1.0f, -1.0f, 0xffff00ff},
    {-1.0f, -1.0f, -1.0f, 0xffffff00},
    { 1.0f, -1.0f, -1.0f, 0xffffffff},
};

const uint16_t kCubeIndices[] = {
    0, 1, 2, 1, 3, 2,
    4, 6, 5, 5, 6, 7,
    0, 2, 4, 4, 2, 6,
    1, 5, 3, 5, 7, 3,
    0, 4, 1, 4, 5, 1,
    2, 3, 6, 6, 3, 7,
};

// ---- Boite eclairee (meme format de sommets que les modeles : position, normale, UV)
struct BoxVertex {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
};

BoxVertex kBoxVertices[24];
uint16_t  kBoxIndices[36];

void buildBox() {
    // Pour chaque face : 4 coins (sens anti-horaire vu de l'exterieur) et la normale.
    const float faces[6][4][3] = {
        {{-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}}, // +Z
        {{ 1,-1,-1}, {-1,-1,-1}, {-1, 1,-1}, { 1, 1,-1}}, // -Z
        {{ 1,-1, 1}, { 1,-1,-1}, { 1, 1,-1}, { 1, 1, 1}}, // +X
        {{-1,-1,-1}, {-1,-1, 1}, {-1, 1, 1}, {-1, 1,-1}}, // -X
        {{-1, 1, 1}, { 1, 1, 1}, { 1, 1,-1}, {-1, 1,-1}}, // +Y (dessus)
        {{-1,-1,-1}, { 1,-1,-1}, { 1,-1, 1}, {-1,-1, 1}}, // -Y
    };
    const float normals[6][3] = {{0,0,1}, {0,0,-1}, {1,0,0}, {-1,0,0}, {0,1,0}, {0,-1,0}};
    const float uvs[4][2] = {{0,0}, {1,0}, {1,1}, {0,1}};
    for (int f = 0; f < 6; ++f) {
        for (int c = 0; c < 4; ++c) {
            kBoxVertices[f * 4 + c] = {faces[f][c][0], faces[f][c][1], faces[f][c][2],
                                       normals[f][0], normals[f][1], normals[f][2], uvs[c][0], uvs[c][1]};
        }
        const uint16_t b = static_cast<uint16_t>(f * 4);
        const uint16_t idx[6] = {b, uint16_t(b + 1), uint16_t(b + 2), b, uint16_t(b + 2), uint16_t(b + 3)};
        for (int i = 0; i < 6; ++i) kBoxIndices[f * 6 + i] = idx[i];
    }
}

} // namespace

bool Renderer::init(const Window& window) {
    bgfx::renderFrame(); // force le rendu en mono-thread (pas de thread de rendu separe)

    bgfx::Init init;
#if defined(_WIN32)
    init.type = bgfx::RendererType::Direct3D11; // D3D12 viendra plus tard (shaders DXIL)
#else
    init.type = bgfx::RendererType::Count; // auto : Vulkan / OpenGL sur Linux
#endif
    init.swapChain.nwh = window.nativeWindow();
    init.swapChain.ndt = window.nativeDisplay();
    if (!init.swapChain.nwh) {
        std::fprintf(stderr, "Impossible de recuperer le handle natif de la fenetre\n");
        return false;
    }
    m_width  = static_cast<uint32_t>(window.pixelWidth());
    m_height = static_cast<uint32_t>(window.pixelHeight());
    init.swapChain.width  = m_width;
    init.swapChain.height = m_height;
    init.reset            = m_vsync ? BGFX_RESET_VSYNC : BGFX_RESET_NONE;

    if (!bgfx::init(init)) {
        std::fprintf(stderr, "bgfx::init a echoue\n");
        return false;
    }
    m_initialized = true;

    bgfx::setDebug(BGFX_DEBUG_TEXT); // sans ce flag, dbgTextPrintf n'affiche rien
    bgfx::setViewClear(kMainView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, 0x1a1a2eff, 1.0f, 0);

    // --- Cube
    m_colorLayout.begin()
        .add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0,   4, bgfx::AttribType::Uint8, true)
        .end();
    m_cubeVbh = bgfx::createVertexBuffer(bgfx::makeRef(kCubeVertices, sizeof(kCubeVertices)), m_colorLayout);
    m_cubeIbh = bgfx::createIndexBuffer(bgfx::makeRef(kCubeIndices, sizeof(kCubeIndices)));

    // --- Shaders et uniforms
    m_cubeProgram = loadProgram("vs_cube", "fs_cube");
    m_meshProgram = loadProgram("vs_mesh", "fs_mesh");
    m_uLightDir   = bgfx::createUniform("u_lightDir", bgfx::UniformType::Vec4);
    m_uColor      = bgfx::createUniform("u_color",    bgfx::UniformType::Vec4);
    m_uSampler    = bgfx::createUniform("s_texColor", bgfx::UniformType::Sampler);

    m_uUvScale    = bgfx::createUniform("u_uvScale",  bgfx::UniformType::Vec4);

    const uint8_t white[4] = {255, 255, 255, 255};
    m_whiteTexture = createTextureRGBA8(white, 1, 1);

    // Damier 2 x 2 cases (64 x 64 pixels), repete sur le sol : donne un repere pour voir les mouvements.
    uint8_t checker[64 * 64 * 4];
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const bool light = ((x / 32) + (y / 32)) % 2 == 0;
            const uint8_t v = light ? 255 : 175;
            uint8_t* p = checker + (y * 64 + x) * 4;
            p[0] = v; p[1] = v; p[2] = v; p[3] = 255;
        }
    }
    m_checkerTexture = createTextureRGBA8(checker, 64, 64);

    // Boite eclairee
    buildBox();
    bgfx::VertexLayout boxLayout;
    boxLayout.begin()
        .add(bgfx::Attrib::Position,  3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Normal,    3, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .end();
    m_boxVbh = bgfx::createVertexBuffer(bgfx::makeRef(kBoxVertices, sizeof(kBoxVertices)), boxLayout);
    m_boxIbh = bgfx::createIndexBuffer(bgfx::makeRef(kBoxIndices, sizeof(kBoxIndices)));
    return true;
}

void Renderer::shutdown() {
    if (!m_initialized) return;
    if (bgfx::isValid(m_boxIbh))       bgfx::destroy(m_boxIbh);
    if (bgfx::isValid(m_boxVbh))       bgfx::destroy(m_boxVbh);
    if (bgfx::isValid(m_checkerTexture)) bgfx::destroy(m_checkerTexture);
    if (bgfx::isValid(m_whiteTexture)) bgfx::destroy(m_whiteTexture);
    if (bgfx::isValid(m_uUvScale))    bgfx::destroy(m_uUvScale);
    if (bgfx::isValid(m_uSampler))    bgfx::destroy(m_uSampler);
    if (bgfx::isValid(m_uColor))      bgfx::destroy(m_uColor);
    if (bgfx::isValid(m_uLightDir))   bgfx::destroy(m_uLightDir);
    if (bgfx::isValid(m_meshProgram)) bgfx::destroy(m_meshProgram);
    if (bgfx::isValid(m_cubeProgram)) bgfx::destroy(m_cubeProgram);
    if (bgfx::isValid(m_cubeIbh))     bgfx::destroy(m_cubeIbh);
    if (bgfx::isValid(m_cubeVbh))     bgfx::destroy(m_cubeVbh);
    bgfx::shutdown();
    m_initialized = false;
}

void Renderer::resize(uint32_t width, uint32_t height) {
    m_width  = width;
    m_height = height;
    bgfx::SwapChain sc; // les champs laisses a leur valeur par defaut restent inchanges
    sc.width  = width;
    sc.height = height;
    bgfx::reset(m_vsync ? BGFX_RESET_VSYNC : BGFX_RESET_NONE, &sc);
}

void Renderer::setVsync(bool enabled) {
    m_vsync = enabled;
    bgfx::reset(m_vsync ? BGFX_RESET_VSYNC : BGFX_RESET_NONE); // sans SwapChain : la fenetre n'est pas touchee
}

void Renderer::beginFrame(const Camera& camera) {
    const float aspect = (m_height > 0) ? static_cast<float>(m_width) / static_cast<float>(m_height) : 1.0f;
    float view[16], proj[16];
    camera.viewMatrix(view);
    camera.projMatrix(proj, aspect, bgfx::getCaps()->homogeneousDepth);

    bgfx::setViewTransform(kMainView, view, proj);
    bgfx::setViewRect(kMainView, 0, 0, static_cast<uint16_t>(m_width), static_cast<uint16_t>(m_height));
    bgfx::touch(kMainView); // force l'affichage de la vue meme sans draw call
    bgfx::dbgTextClear();
}

void Renderer::drawCube(const float* world) {
    bgfx::setTransform(world);
    bgfx::setVertexBuffer(0, m_cubeVbh);
    bgfx::setIndexBuffer(m_cubeIbh);
    bgfx::setState(BGFX_STATE_DEFAULT);
    bgfx::submit(kMainView, m_cubeProgram);
}

void Renderer::drawBox(const float* world, const float color[4], bool checker, float repeat) {
    const float lightDir[4] = {0.4f, 0.8f, -0.5f, 0.0f};
    const float uvScale[4]  = {repeat, repeat, 0.0f, 0.0f};
    bgfx::setTransform(world);
    bgfx::setVertexBuffer(0, m_boxVbh);
    bgfx::setIndexBuffer(m_boxIbh);
    bgfx::setUniform(m_uLightDir, lightDir);
    bgfx::setUniform(m_uColor, color);
    bgfx::setUniform(m_uUvScale, uvScale);
    bgfx::setTexture(0, m_uSampler, checker ? m_checkerTexture : m_whiteTexture);
    bgfx::setState(BGFX_STATE_DEFAULT & ~BGFX_STATE_CULL_MASK);
    bgfx::submit(kMainView, m_meshProgram);
}

void Renderer::drawModel(const Model& model, const float* world) {
    const float lightDir[4] = {0.4f, 0.8f, -0.5f, 0.0f};
    const float uvScale[4]  = {1.0f, 1.0f, 0.0f, 0.0f};
    for (const MeshPart& part : model.parts()) {
        bgfx::setTransform(world);
        bgfx::setVertexBuffer(0, part.vbh);
        bgfx::setIndexBuffer(part.ibh);
        bgfx::setUniform(m_uLightDir, lightDir);
        bgfx::setUniform(m_uColor, part.color);
        bgfx::setUniform(m_uUvScale, uvScale);
        bgfx::setTexture(0, m_uSampler, bgfx::isValid(part.tex) ? part.tex : m_whiteTexture);
        // pas de culling : les modeles ont des conventions de sens des faces variables
        bgfx::setState(BGFX_STATE_DEFAULT & ~BGFX_STATE_CULL_MASK);
        bgfx::submit(kMainView, m_meshProgram);
    }
}

void Renderer::drawCrosshair(bool hit) {
    // Vue 2D : repere en pixels, origine en haut a gauche
    float view[16], proj[16];
    bx::mtxIdentity(view);
    bx::mtxOrtho(proj, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 0.0f, 100.0f, 0.0f,
                 bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewTransform(kUiView, view, proj);
    bgfx::setViewRect(kUiView, 0, 0, static_cast<uint16_t>(m_width), static_cast<uint16_t>(m_height));

    // Quatre traits (haut, bas, gauche, droite) autour du centre, avec un contour noir pour rester lisible partout.
    const float s   = std::max(1.0f, static_cast<float>(m_height) / 720.0f); // suit la taille de la fenetre
    const float cx  = 0.5f * static_cast<float>(m_width), cy = 0.5f * static_cast<float>(m_height);
    const float gap = (hit ? 7.0f : 4.0f) * s, len = 9.0f * s, thick = 1.0f * s, outline = 1.0f * s;
    const uint32_t color = hit ? 0xff2020ffu : 0xffffffffu; // ABGR
    const uint32_t black = 0xff000000u;

    struct Vertex { float x, y, z; uint32_t abgr; };
    Vertex verts[8 * 6];
    uint32_t n = 0;
    auto rect = [&](float x0, float y0, float x1, float y1, uint32_t abgr) {
        const Vertex v[6] = {{x0, y0, 0.0f, abgr}, {x1, y0, 0.0f, abgr}, {x1, y1, 0.0f, abgr},
                             {x0, y0, 0.0f, abgr}, {x1, y1, 0.0f, abgr}, {x0, y1, 0.0f, abgr}};
        for (const Vertex& vv : v) verts[n++] = vv;
    };
    for (int pass = 0; pass < 2; ++pass) {
        const float e = (pass == 0) ? outline : 0.0f; // passe 0 : contour (plus gros), passe 1 : trait colore
        const uint32_t c = (pass == 0) ? black : color;
        rect(cx - thick - e, cy - gap - len - e, cx + thick + e, cy - gap + e, c);        // haut
        rect(cx - thick - e, cy + gap - e,       cx + thick + e, cy + gap + len + e, c); // bas
        rect(cx - gap - len - e, cy - thick - e, cx - gap + e,   cy + thick + e, c);      // gauche
        rect(cx + gap - e,       cy - thick - e, cx + gap + len + e, cy + thick + e, c);  // droite
    }

    bgfx::TransientVertexBuffer tvb;
    if (bgfx::getAvailTransientVertexBuffer(n, m_colorLayout) < n) return;
    bgfx::allocTransientVertexBuffer(&tvb, n, m_colorLayout);
    std::copy(verts, verts + n, reinterpret_cast<Vertex*>(tvb.data));
    bgfx::setVertexBuffer(0, &tvb);
    bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A); // pas de profondeur : toujours par-dessus la scene
    bgfx::submit(kUiView, m_cubeProgram);
}

void Renderer::text(int x, int y, uint8_t attr, const char* format, ...) {
    va_list args;
    va_start(args, format);
    bgfx::dbgTextPrintfVargs(static_cast<uint16_t>(x), static_cast<uint16_t>(y), attr, format, args);
    va_end(args);
}

void Renderer::endFrame() {
    bgfx::frame();
}

const char* Renderer::rendererName() const {
    return bgfx::getRendererName(bgfx::getRendererType());
}
