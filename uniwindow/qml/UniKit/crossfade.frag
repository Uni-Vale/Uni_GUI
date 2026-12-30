#version 440
// Смешивание двух кадров окна (смена стиля). В отличие от наложения одного на другой
// не складывает их прозрачности: полупрозрачное окно остаётся таким же всю анимацию.
// Сборка: pyside6-qsb --qt6 -o crossfade.frag.qsb crossfade.frag
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float progress;
};
layout(binding = 1) uniform sampler2D fromImage;
layout(binding = 2) uniform sampler2D toImage;

void main() {
    fragColor = mix(texture(fromImage, qt_TexCoord0), texture(toImage, qt_TexCoord0), progress) * qt_Opacity;
}
