#version 330 core
in vec3 world,N,local;
in float oxygen,kind;
out vec4 frag;
uniform vec3 eye;
uniform float time,pressure,saturation;
uniform int mode;
uniform float sustain;
uniform float presence,air,impact,sub;
uniform bool glowPass;
float hash(vec3 p){p=fract(p*.3183099+vec3(.1,.2,.3));p*=17.;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
float noise(vec3 p){vec3 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(mix(hash(i),hash(i+vec3(1,0,0)),f.x),mix(hash(i+vec3(0,1,0)),hash(i+vec3(1,1,0)),f.x),f.y),mix(mix(hash(i+vec3(0,0,1)),hash(i+vec3(1,0,1)),f.x),mix(hash(i+vec3(0,1,1)),hash(i+vec3(1,1,1)),f.x),f.y),f.z);}
void main(){
    vec3 toEye=eye-world;
    float dist=length(toEye);
    vec3 n=normalize(N),v=toEye/max(dist,1e-5);if(dot(n,v)<0.)n=-n;
    if(glowPass){
        float e=1.-abs(dot(n,v));
        float edge=e*e;
        vec3 tint=kind<.5?vec3(1.,.16,.045):vec3(.2,.65,1.);
        frag=vec4(tint,edge*(.018+pressure*.025));return;
    }
    vec3 light=normalize(vec3(-8.,10.,12.)-world*.25);
    float diffuse=max((dot(n,light)+.35)*(1./1.35),0.);
    float backDot=max(dot(-n,light),0.);
    float back=backDot*backDot;
    float rimBase=1.-max(dot(n,v),0.);
    float rim=rimBase*rimBase*rimBase;
    float spec=pow(max(dot(n,normalize(light+v)),0.),42.);
    float textureNoise=hash(floor(local*48.));
    vec3 base=mix(vec3(.25,.021,.041),vec3(.64,.075,.052),oxygen);
    float rough=.94+textureNoise*.12;
    vec3 c;
    if(kind>5.5){
        float a=atan(world.y,world.x);
        vec2 grid=vec2(a*7.+sin(world.z*.2)*.16,world.z*.36);
        grid.x+=mod(floor(grid.y),2.)*.5;
        vec2 q=abs(fract(grid)-.5);
        float seam=smoothstep(.43,.49,max(q.x,q.y));
        float tissue=sin(world.z*2.7+sin(a*19.))*.035+.06;
        base=vec3(.19,.045,.042)*(1.-seam*.44)+tissue*vec3(.25,.11,.08);
        float b1=(world.z-59.)*(1./5.);
        float b2=(world.z-100.)*(1./7.);
        float branches=exp(-b1*b1)*pow(max(0.,cos(a-1.8)),48.)+exp(-b2*b2)*pow(max(0.,cos(a+1.2)),40.);
        base*=1.-branches*.94;
        float farDot=max(0.,dot(n,normalize(vec3(0,0,70)-world)));
        c=base*(.35+diffuse*.55)+vec3(.12,.025,.012)*(farDot*farDot*farDot);
        float wave=pow(max(0.,sin(world.z*.22-time*5.)),18.);
        float sDot=max(0.,cos(a*2.+world.z*.085-time*.7));
        float s2=sDot*sDot;
        c+=vec3(.018,.095,.18)*sustain*(s2*s2);
        c=c*.4+seam*vec3(.035,.009,.006)+wave*(pressure*.45+impact*1.3)*vec3(.7,.16,.045);
    }else{
        if(kind>.5&&kind<1.5){base=vec3(.57,.53,.39);float nucleus=noise(local*3.5);base=mix(vec3(.23,.15,.24),base,smoothstep(.32,.56,nucleus));rough=.84+textureNoise*.3;spec*=.4;}
        if(kind>1.5&&kind<2.5){base=vec3(.62,.39,.17);spec*=.6;}
        if(kind>2.5&&kind<3.5){base=vec3(.45,.66,.68);spec*=1.7;}
        if(kind>3.5&&kind<4.5){base=vec3(.24,.38,.21);}
        if(kind>4.5){base=vec3(.65,.48,.25);}
        vec3 fill=normalize(vec3(9.,-3.,20.)-world*.18);
        float cool=max(dot(n,fill),0.);
        float thickness=.22+.7*abs(local.z);
        vec3 transmission=exp(-thickness*vec3(1.2,4.5,7.));
        float scatDot=max(dot(v,-light+n*.3),0.);
        float scatter=scatDot*scatDot*scatDot;
        c=base*rough*(.13+diffuse*1.35)+base*back*.35;
        c+=vec3(.035,.25,.38)*cool*(.12+presence*.65+rim*.7);
        c+=transmission*vec3(.85,.2,.055)*scatter*(.7+pressure*.4);
        c+=vec3(1.6,.8,.38)*spec*(.32+air*.9)+rim*base*vec3(1.,.65,.5)*.4;
        // Warm transmitted light gives thin membrane edges their characteristic glow.
        vec3 glow=mix(vec3(1.,.11,.055),vec3(.15,.75,1.),clamp((kind-1.)*.5,0.,1.));
        c+=glow*(rim*(.4+pressure*.75)+pressure*.035);
    }
    float fog=1.-exp(-dist*.023);
    vec3 haze=mix(vec3(.003,.001,.004),vec3(.008,.001,.002),saturation);
    c=mix(c,haze,clamp(fog,0.,.97));
    // Preserve linear HDR radiance. Bloom and display transfer happen once in composite.
    c*=1.3;
    frag=vec4(c,1.);
}
