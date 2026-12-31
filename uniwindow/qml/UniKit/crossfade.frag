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
    float fromRadius;       // радиус углов окна в прежнем виде, логические пиксели
    float toRadius;         // и в новом
    vec2 itemSize;
};
layout(binding = 1) uniform sampler2D fromImage;
layout(binding = 2) uniform sampler2D toImage;

// Расстояние до края прямоугольника со скруглением r (внутри < 0).
// q - расстояния от точки до ближайших боковой и горизонтальной сторон.
float edge(vec2 q, float r) {
    if (q.x < r && q.y < r) return length(vec2(r) - q) - r;
    return -min(q.x, q.y);
}

// Кадр с углами радиуса own, показанный в окне с углами радиуса r: там, где угол
// кадра круглее нужного, его край "растягивается" наружу, и угол заполнен.
vec4 frame(sampler2D image, float own, float r) {
    vec2 uv = qt_TexCoord0;
    vec2 p = uv * itemSize;
    vec2 q = min(p, itemSize - p);
    float d = edge(q, r);
    if (own > r + 0.5 && q.x < own && q.y < own) {
        vec2 toCentre = vec2(own) - q;
        vec2 normal = -toCentre / max(length(toCentre), 0.001);
        vec2 moved = q - normal * (edge(q, own) - d);
        uv = mix(moved, itemSize - moved, step(itemSize * 0.5, p)) / itemSize;
    }
    float mask = abs(own - r) > 0.5 ? clamp(0.5 - d, 0.0, 1.0) : 1.0;
    return texture(image, uv) * mask;
}

void main() {
    float r = mix(fromRadius, toRadius, progress);
    fragColor = mix(frame(fromImage, fromRadius, r), frame(toImage, toRadius, r), progress) * qt_Opacity;
}
