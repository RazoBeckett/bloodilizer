#pragma once
#include <math.h>
#include <string.h>

// 48 kHz mono, 1024 samples per analysis frame. Keep eight seconds of attacks.
typedef struct {
    double previous[384], history[384], out[12],reference[10], peak, floor_flux;
    int frames, quiet;
} Rhythm;

static double tempo_score(const double *h,int lag){
    double ab=0,aa=0,bb=0;
    for(int i=lag;i<384;i++){
        double a=h[i],b=h[i-lag];
        ab+=a*b;aa+=a*a;bb+=b*b;
    }
    return ab/sqrt(aa*bb+1e-12);
}

static double estimate_tempo(const double *h){
    double best=.18,period=0;
    for(int lag=15;lag<=43;lag++){
        double l=tempo_score(h,lag-1),m=tempo_score(h,lag),r=tempo_score(h,lag+1);
        if(m<=l||m<r)continue;
        double score=m+.45*(l+r)+.32*tempo_score(h,2*lag);
        // Prefer the fundamental when a multiple scores only slightly higher.
        if(score>best && !(period>0 && fabs(lag-2*period)<2 && score<best*1.45)){
            period=lag+.5*(r-l)/(2*m-l-r);
            best=score;
        }
    }
    return period?60.*48000./1024./period:0;
}

static void analyze(Rhythm *a,const float *re,const float *im,double rms){
    if(rms<.0001){
        if(++a->quiet>35){memset(a,0,sizeof *a);return;}
    }else a->quiet=0;
    double power[10]={0},flux=0;
    for(int k=1;k<384;k++){
        double p=(re[k]*re[k]+im[k]*im[k])/262144.;
        double hz=k*46.875;
        int band=hz<90?5:hz<250?0:hz<600?6:hz<2000?1:hz<6000?7:8;
        power[band]+=p;
        double magnitude=log1p(120*sqrt(p));
        flux+=fmax(0,magnitude-a->previous[k]);
        a->previous[k]=magnitude;
    }
    a->peak=fmax(.012,fmax(rms,a->peak*.997));
    a->floor_flux+=.055*(flux-a->floor_flux);
    double attack=fmin(1,fmax(0,(flux-1.25*a->floor_flux)/(a->floor_flux+1.)));
    memmove(a->history,a->history+1,383*sizeof(double));
    a->history[383]=attack;
    a->out[3]=fmax(attack,a->out[3]*.49);
    a->out[2]=rms/a->peak;
    for(int i=0;i<9;i++){
        if(i>=2&&i<=4)continue;
        double level=fmin(1,sqrt(power[i])*(i==8?6:i==7?3:1.6)/a->peak);
        // A slowly moving reference lifts quieter bands without amplifying silence.
        a->reference[i]+=.009*(level-a->reference[i]);
        level=fmin(1,level*.55/(.25+a->reference[i]));
        a->out[i]+=(level-a->out[i])*(level>a->out[i]?.72:.19);
    }
    double total=0;
    for(int i=0;i<9;i++)total+=power[i];
    double share=(power[0]+power[5])/(total+1e-10);
    a->out[10]+=.18*(share-a->out[10]);
    double sustain=a->out[1]*(1.-.6*attack);
    a->out[11]+=(sustain-a->out[11])*(rms<.001?.35:.025);
    if(++a->frames>=120&&a->frames%16==0)a->out[9]=estimate_tempo(a->history);
}
