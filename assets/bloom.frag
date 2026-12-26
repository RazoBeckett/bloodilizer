#version 330 core
in vec2 uv;
out vec4 frag;
uniform sampler2D source;
uniform vec2 texel;
uniform int pass;
void main(){
    vec3 c=vec3(0);
    for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
        float w=float((x==0?2:1)*(y==0?2:1))/16.;
        vec3 sampleColor=texture(source,uv+vec2(x,y)*texel).rgb;
        if(pass==0)sampleColor*=smoothstep(1.4,3.,max(sampleColor.r,max(sampleColor.g,sampleColor.b)));
        c+=sampleColor*w;
    }
    frag=vec4(c*(pass==2?.55:1.),1);
}
