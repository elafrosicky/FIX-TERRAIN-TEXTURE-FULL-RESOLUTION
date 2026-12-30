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
