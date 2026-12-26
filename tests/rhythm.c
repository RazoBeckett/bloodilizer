#include "../native/rhythm.h"
#include <stdio.h>
#include <assert.h>
int main(void){
    float re[384]={0},im[384]={0};
    for(int bpm=75;bpm<=180;bpm+=15){
        Rhythm a={0};
        for(int i=0;i<480;i++){
            double d=i*1024.*bpm/(48000.*60.);
            re[2]=80*exp(-80*(d-floor(d)));
            analyze(&a,re,im,.1);
        }
        printf("%d -> %.1f\n",bpm,a.out[9]);
        assert(fabs(a.out[9]-bpm)<4);
    }
    int bins[]={1,3,9,25,80,210},outputs[]={5,0,6,1,7,8};
    for(int i=0;i<6;i++){
        Rhythm a={0};
        memset(re,0,sizeof re);
        re[bins[i]]=80;
        analyze(&a,re,im,.1);
        for(int j=0;j<6;j++)assert((a.out[outputs[j]]>0)==(i==j));
    }
}
