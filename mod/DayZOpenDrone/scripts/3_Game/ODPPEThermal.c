class ODPPEThermal extends PPERequester_GameplayBase
{
    protected static const int LAYER_OD_THERMAL = 650;

    override protected void OnStart(Param par = null)
    {
        super.OnStart(par);
        ApplyThermalProfile();
    }

    protected void ApplyThermalProfile()
    {
        SetTargetValueFloat(PostProcessEffectType.Colors, PPEColors.PARAM_SATURATION, false, 0.0, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueFloat(PostProcessEffectType.Colors, PPEColors.PARAM_CONTRAST, false, 1.9, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueColor(PostProcessEffectType.Colors, PPEColors.PARAM_COLORIZATIONCOLOR, {1.0, 0.78, 0.48, 0.0}, LAYER_OD_THERMAL, PPOperators.MULTIPLICATIVE);
        SetTargetValueFloat(PostProcessEffectType.Colors, PPEColors.PARAM_BRIGHTNESS, false, 0.88, LAYER_OD_THERMAL, PPOperators.SET);

        SetTargetValueColor(PostProcessEffectType.Glow, PPEGlow.PARAM_COLORIZATIONCOLOR, {1.0, 0.85, 0.62, 0.0}, LAYER_OD_THERMAL, PPOperators.MULTIPLICATIVE);
        SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_SATURATION, false, 0.1, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_CONTRAST, false, 1.2, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_BLOOMTHRESHOLD, false, 0.48, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_BLOOMSTEEPNESS, false, 2.0, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueFloat(PostProcessEffectType.Glow, PPEGlow.PARAM_BLOOMINTENSITY, false, 1.3, LAYER_OD_THERMAL, PPOperators.SET);

        SetTargetValueFloat(PPEExceptions.EXPOSURE, PPEExposureNative.PARAM_INTENSITY, false, 0.8, PPEExposureNative.L_0_NVG_OPTIC, PPOperators.ADD);

        SetTargetValueFloat(PostProcessEffectType.FilmGrain, PPEFilmGrain.PARAM_SHARPNESS, false, 4.0, LAYER_OD_THERMAL, PPOperators.SET);
        SetTargetValueFloat(PostProcessEffectType.FilmGrain, PPEFilmGrain.PARAM_GRAINSIZE, false, 1.1, LAYER_OD_THERMAL, PPOperators.SET);
    }

    override protected void OnStop(Param par = null)
    {
        super.OnStop(par);
    }
}

modded class PPERequesterRegistrations
{
    override protected void RegisterAdditionalRequesters()
    {
        super.RegisterAdditionalRequesters();
        PPERequesterBank.RegisterRequester(ODPPEThermal);
    }
}
