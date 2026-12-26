#version 330 core
uniform float travel,spark;
uniform mat4 view,projection;
uniform float time,pressure,flow,height;
out vec3 tint;
out float opacity;
float rand(float x){return fract(sin(x*127.1)*43758.5453);}
void main(){
    float id=float(gl_VertexID),seed=floor(id/6.);
    float trail=mod(id,6.);
    float t=time-trail*.012;
    float angle=rand(seed+1.)*6.28318+t*(.08+rand(seed+3.)*.12);
    float r=2.+rand(seed+8.)*11.;
    float z=mod(rand(seed+4.)*150.-travel+15000.,150.)-8.;
    z+=trail*(.035+flow*.006);
    vec3 pos=vec3(cos(angle)*r,sin(angle)*r,z);
    pos.xy+=vec2(sin(z*.09+t),cos(z*.07-t))*(.3+pressure*.3);
    vec4 p=view*vec4(pos,1);gl_Position=projection*p;
    float size=mix(.035,.12,rand(seed+5.));
    gl_PointSize=clamp(size*height/max(1.,-p.z),1.,12.);
    tint=mix(vec3(.16,.65,1.3),vec3(2.8,.65,.12),clamp(rand(seed+6.)-.65*spark,0.,1.));
    opacity=(1.-trail/6.)*(.24+spark*1.6)*exp(-abs(z)*.012);
}
