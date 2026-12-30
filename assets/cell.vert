#version 330 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec3 origin;
layout(location=3) in vec4 motion;
layout(location=4) in vec2 biology;
layout(location=5) in vec4 rot;
layout(location=6) in vec2 rotx;
uniform mat4 view,projection;
uniform float time,pressure,radius;
uniform int objectType;
uniform float sub;
out vec3 world, N,local;
out float oxygen,kind;
mat3 rotateX(float s,float c){return mat3(1,0,0,0,c,s,0,-s,c);}
mat3 rotateY(float s,float c){return mat3(c,0,-s,0,1,0,s,0,c);}
mat3 rotateZ(float s,float c){return mat3(c,s,0,-s,c,0,0,0,1);}
void main(){
    local=position;oxygen=biology.x;kind=biology.y;
    vec3 p=position,n=normal;
    if(objectType==1){
        float z=p.z;
        float r=15.-(15.-radius)*exp(-(z-30.)*(z-30.)/160.)+.25*sin(z*.15+time);
        float a=atan(p.y,p.x);
        float wrinkles=.18*sin(a*18.+sin(z*.6))+.12*sin(z*2.1+a*9.);
        r+=sub*.85+wrinkles+pressure*.12*sin(z*.4-time*3.);
        p.xy*=r;
        p.x+=2.4*sin(z*.018);p.y+=1.3*sin(z*.027);
        N=n;world=p;kind=6.;
    }else{
        float deform=motion.w;
        float pulse=1.+pressure*.13;
        vec3 scale=vec3(1.+deform*.65,1.-deform*.32,1./(1.+deform*.2))*pulse;
        if(kind==1.){
            float folds=sin(p.x*21.+sin(p.z*16.))*sin(p.y*19.)*.035+sin(p.z*43.+p.x*35.)*.018;
            p*=1.+folds;
        }
        if(kind==2.){scale=vec3(1.,.65,1.);p*=1.+deform*.13*sin(p.x*22.+p.y*18.);}
        if(kind==4.)scale=vec3(.6,.6,1.7);
        if(kind==5.)scale=vec3(.017,.017,1.);
        if(kind==0.){
            float membraneWave=sin(atan(p.y,p.x)*5.-time*(2.+pressure*5.));
            p.z+=deform*.16*p.x*p.x+(.018+pressure*.055)*membraneWave*length(p.xy);
        }
        mat3 rotation=rotateZ(rot.x,rot.y)*rotateY(rot.z,rot.w)*rotateX(rotx.x,rotx.y);
        if(kind==5.)rotation=rotateZ(rot.x,rot.y)*rotateY(rot.z,rot.w);
        world=origin+rotation*(p*scale*motion.z);
        N=normalize(rotation*(n/scale));
    }
    gl_Position=projection*view*vec4(world,1.);
}
