#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace
{
    // Outer cells of the loaded grid use a "LOD blend" land material that fades
    // the real LAND layers into the low-res LOD terrain texture.
    // terrainTexFade is the strength of that blend: 0 = full landscape textures.
    struct SetupMaterialHook
    {
        static void thunk(RE::BSShader* a_shader, const RE::BSShaderMaterial* a_material)
        {
            if (a_material &&
                a_material->GetFeature() == RE::BSShaderMaterial::Feature::kMultiTexLandLODBlend) {
                auto* land = static_cast<RE::BSLightingShaderMaterialLandscape*>(
                    const_cast<RE::BSShaderMaterial*>(a_material));
                land->terrainTexFade = 0.0f;
            }
            func(a_shader, a_material);
        }

        static inline REL::Relocation<decltype(thunk)> func;

        static void Install()
        {
            REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_BSLightingShader[0] };
            func = vtbl.write_vfunc(0x4, thunk);  // BSShader::SetupMaterial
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
    .Version = REL::Version{ 1, 0, 0, 0 },
    .Name = "FullLandTextures"
)
SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    InitLog();
    SetupMaterialHook::Install();
    SKSE::log::info("FullLandTextures: SetupMaterial hook installed");
    return true;
}
