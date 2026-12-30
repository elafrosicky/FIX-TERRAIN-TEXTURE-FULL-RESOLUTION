#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace
{
    struct SetupMaterialHook
    {
        static void thunk(RE::BSShader* a_shader, const RE::BSShaderMaterial* a_material)
        {
            if (a_material &&
                a_material->GetFeature() == RE::BSShaderMaterial::Feature::kMultiTexLandLODBlend) {
                auto* land = static_cast<RE::BSLightingShaderMaterialLandscape*>(
                    const_cast<RE::BSShaderMaterial*>(a_material));
                static int count = 0;
                if (count < 20) {
                    ++count;
                    SKSE::log::info("LOD blend material, fade antes = {}", land->terrainTexFade);
                }
                land->terrainTexFade = 0.0f;
            }
            func(a_shader, a_material);
        }

        static inline REL::Relocation<decltype(thunk)> func;

        static void Install()
        {
            REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_BSLightingShader[0] };
            func = vtbl.write_vfunc(0x4, thunk);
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
    SKSE::log::info("FullLandTextures: hook instalado");
    return true;
}
