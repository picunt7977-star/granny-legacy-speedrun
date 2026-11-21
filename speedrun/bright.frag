#version 300 es
// Осветление Granny: гамма + подъём теней (включается только когда активно окно игры)
precision highp float;
in vec2 v_texcoord;
uniform sampler2D tex;
out vec4 fragColor;
const float GAMMA = 1.8;   // больше = светлее тени
const float GAIN  = 1.15;  // общая яркость
void main() {
    vec4 c = texture(tex, v_texcoord);
    vec3 rgb = pow(clamp(c.rgb, 0.0, 1.0), vec3(1.0 / GAMMA)) * GAIN;
    fragColor = vec4(clamp(rgb, 0.0, 1.0), c.a);
}
