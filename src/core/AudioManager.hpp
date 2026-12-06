#pragma once

namespace trp {

enum class SfxType {
    UiMove,
    UiConfirm,
    UiBack,
    AttractionHover,
    AttractionEnter,
    Hop
};

namespace AudioManager {

void Init();
void Shutdown();
void Update(float dt, bool inMenuOrHub);
void ApplySettings();
void PlaySfx(SfxType type);

} // namespace AudioManager

} // namespace trp
