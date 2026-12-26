#version 330 core
in vec3 tint;
in float opacity;
out vec4 frag;
void main(){vec2 p=gl_PointCoord*2.-1.;float r=dot(p,p);if(r>1.)discard;float glow=exp(-r*4.)*(1.-r);frag=vec4(tint,glow*opacity);}
