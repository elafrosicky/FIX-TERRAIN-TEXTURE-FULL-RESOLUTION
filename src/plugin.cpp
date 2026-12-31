#include <RE/Skyrim.h>
#include <SKSE/SKSE.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace
{
    struct SetupGeometryHook
    {
        static void thunk(RE::BSShader* a_shader, RE::BSRenderPass* a_pass, std::uint32_t a_flags)
        {
            if (a_pass && a_pass->shaderProperty && a_pass->shaderProperty->material) {
                auto* material = a_pass->shaderProperty->material;
                const auto feature = material->GetFeature();
                if (feature == RE::BSShaderMaterial::Feature::kMultiTexLand ||
                    feature == RE::BSShaderMaterial::Feature::kMultiTexLandLODBlend) {
                    auto* land = static_cast<RE::BSLightingShaderMaterialLandscape*>(material);
                    static int count = 0;
                    if (count < 30 && (land->landBlendParams.blue != 0.0f || land->landBlendParams.alpha != 0.0f)) {
                        ++count;
                        SKSE::log::info("feature {} centro = {}, {}", static_cast<int>(feature),
                            land->landBlendParams.blue, land->landBlendParams.alpha);
                    }
                    land->landBlendParams.blue = 0.0f;
                    land->landBlendParams.alpha = 0.0f;
                }
            }
            func(a_shader, a_pass, a_flags);
        }

        static inline REL::Relocation<decltype(thunk)> func;

        static void Install()
        {
            REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_BSLightingShader[0] };
            func = vtbl.write_vfunc(0x6, thunk);  // SetupGeometry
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
    SetupGeometryHook::Install();
    SKSE::log::info("FullLandTextures: hook instalado");
    return true;
}
