#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D source,bloom;
uniform float pressure,time;
uniform float bloomStrength,exposure,vignette;
void main(){
    vec3 c=texture(source,uv).rgb;
    c+=texture(bloom,uv).rgb*(.065+pressure*.025)*bloomStrength;
    c*=exposure;
    // A dark toe keeps low-level HDR radiance from becoming a milky gray veil.
    c=max(c-vec3(.012),vec3(0));
    c=c*c/(c+vec3(.16));
    // Luminance-preserving shoulder avoids turning saturated ruby highlights white.
    float peak=max(c.r,max(c.g,c.b));c*=1./(1.+peak*.32);
    vec2 vuv=(uv-.5)*vec2(1.,.8);
    float vig=1.-vignette*dot(vuv,vuv);
    c=pow(max(c*vig,vec3(0)),vec3(1./2.2));
    frag=vec4(c,1);
}
