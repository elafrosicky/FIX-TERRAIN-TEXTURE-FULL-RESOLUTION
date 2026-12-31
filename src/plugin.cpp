#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>

#include <d3d11.h>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    // Firma DXBC: MD5 con un relleno final distinto al estandar.
    static void Md5Block(std::uint32_t s[4], const std::uint8_t* p)
    {
        static constexpr std::uint32_t K[64] = {
            0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
            0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
            0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
            0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
            0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
            0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
            0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
            0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
        static constexpr int R[16] = { 7, 12, 17, 22, 5, 9, 14, 20, 4, 11, 16, 23, 6, 10, 15, 21 };
        std::uint32_t x[16];
        std::memcpy(x, p, 64);
        std::uint32_t a = s[0], b = s[1], c = s[2], d = s[3];
        for (int i = 0; i < 64; ++i) {
            std::uint32_t f;
            int g;
            if (i < 16) { f = (b & c) | (~b & d); g = i; }
            else if (i < 32) { f = (d & b) | (~d & c); g = (5 * i + 1) & 15; }
            else if (i < 48) { f = b ^ c ^ d; g = (3 * i + 5) & 15; }
            else { f = c ^ (b | ~d); g = (7 * i) & 15; }
            const std::uint32_t v = a + f + K[i] + x[g];
            const int r = R[(i / 16) * 4 + (i & 3)];
            a = d; d = c; c = b;
            b += (v << r) | (v >> (32 - r));
        }
        s[0] += a; s[1] += b; s[2] += c; s[3] += d;
    }

    static void SignDxbc(std::vector<std::uint8_t>& code)
    {
        std::uint32_t s[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
        const std::uint8_t* data = code.data() + 20;
        const auto size = static_cast<std::uint32_t>(code.size() - 20);
        const std::uint32_t bits = size * 8, tail = (bits >> 2) | 1;
        const std::uint32_t full = size / 64, rest = size % 64;
        for (std::uint32_t i = 0; i < full; ++i) {
            Md5Block(s, data + i * 64);
        }
        std::uint8_t block[64] = {};
        if (rest >= 56) {
            std::memcpy(block, data + full * 64, rest);
            block[rest] = 0x80;
            Md5Block(s, block);
            std::memset(block, 0, 64);
        } else {
            std::memcpy(block + 4, data + full * 64, rest);
            block[4 + rest] = 0x80;
        }
        std::memcpy(block, &bits, 4);
        std::memcpy(block + 60, &tail, 4);
        Md5Block(s, block);
        std::memcpy(code.data() + 4, s, 16);
    }

    constexpr std::uint32_t kOldDistance = 0x46166666;  // 9625.6f
    constexpr float kNewDistance = 1.0e9f;              // nunca mezclar con LOD

    // El juego guarda el bytecode justo despues de la estructura del shader.
    const std::uint8_t* FindBytecode(const RE::BSGraphics::VertexShader* a_vs)
    {
        const auto* base = reinterpret_cast<const std::uint8_t*>(a_vs);
        for (std::size_t off = 0x40; off <= 0x100; off += 4) {
            const auto* p = base + off;
            std::uint32_t total = 0;
            if (std::memcmp(p, "DXBC", 4) == 0) {
                std::memcpy(&total, p + 24, 4);
                if (total == a_vs->byteCodeSize) {
                    return p;
                }
            }
        }
        return nullptr;
    }

    void PatchShaders(RE::BSShader* a_shader)
    {
        int total = 0, found = 0, patched = 0;
        for (auto* vs : a_shader->vertexShaders) {
            ++total;
            if (!vs || !vs->shader || vs->byteCodeSize < 64) {
                continue;
            }
            const auto* code = FindBytecode(vs);
            if (!code) {
                continue;
            }
            ++found;

            std::vector<std::uint8_t> copy(code, code + vs->byteCodeSize);
            bool changed = false;
            for (std::size_t i = 32; i + 4 <= copy.size(); i += 4) {
                std::uint32_t value;
                std::memcpy(&value, &copy[i], 4);
                if (value == kOldDistance) {
                    std::memcpy(&copy[i], &kNewDistance, 4);
                    changed = true;
                }
            }
            if (!changed) {
                continue;
            }
            SignDxbc(copy);

            auto*& slot = reinterpret_cast<ID3D11VertexShader*&>(vs->shader);
            ID3D11Device* device = nullptr;
            slot->GetDevice(&device);
            if (!device) {
                continue;
            }
            ID3D11VertexShader* created = nullptr;
            const auto hr = device->CreateVertexShader(copy.data(), copy.size(), nullptr, &created);
            device->Release();
            if (SUCCEEDED(hr)) {
                slot = created;  // el original no se libera: el juego puede seguir referenciandolo
                ++patched;
            } else {
                SKSE::log::error("CreateVertexShader fallo: {:08X}", static_cast<std::uint32_t>(hr));
            }
        }
        SKSE::log::info("vertex shaders: {} total, {} con bytecode, {} parcheados", total, found, patched);
    }

    struct SetupTechniqueHook
    {
        static bool thunk(RE::BSShader* a_shader, std::uint32_t a_technique)
        {
            static bool done = false;
            if (!done) {
                done = true;
                PatchShaders(a_shader);
            }
            return func(a_shader, a_technique);
        }

        static inline REL::Relocation<decltype(thunk)> func;

        static void Install()
        {
            REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_BSLightingShader[0] };
            func = vtbl.write_vfunc(0x2, thunk);  // SetupTechnique
        }
    };

    void InitLog()
    {
        auto path = SKSE::log::log_directory();
        if (!path) {
            return;
        }
        *path /= "FullLandTextures.log";
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path->string(), true);
        auto log = std::make_shared<spdlog::logger>("global", std::move(sink));
        log->flush_on(spdlog::level::info);
        spdlog::set_default_logger(std::move(log));
    }
}

SKSEPluginInfo(
    .Version = REL::Version{ 1, 1, 0, 0 },
    .Name = "FullLandTextures"
)

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    InitLog();
    SetupTechniqueHook::Install();
    SKSE::log::info("FullLandTextures: hook instalado");
    return true;
}
