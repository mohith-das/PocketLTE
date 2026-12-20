// SPDX-License-Identifier: AGPL-3.0-or-later
// 2026-12-19: host-only adaptation of NoModem scan_selftest (see THIRD_PARTY.md).
// No physical inputs or outputs. Substitute a portable radix-2 FFT for the S3 kernel.
#include "cell_search.h"
#include <math.h>
#include <stdio.h>
#include <time.h>
void fft1024_fwd(float *a) {
    for(unsigned i=1,j=0;i<1024;i++) {
        unsigned b=512;
        while (j&b) { j^=b; b>>=1; }
        j^=b;
        if(i<j) for(unsigned k=0;k<2;k++){
            float tmp=a[2*i+k]; a[2*i+k]=a[2*j+k]; a[2*j+k]=tmp;
        }
    }
    for(unsigned n=2;n<=1024;n*=2) for(unsigned k=0;k<n/2;k++) {
        double angle=-2*M_PI*k/n;
        float c=cos(angle),s=sin(angle);
        for(unsigned i=k;i<1024;i+=n) {
            float *x=a+2*i,*y=x+n;
            float re=y[0]*c-y[1]*s, im=y[1]*c+y[0]*s;
            y[0]=x[0]-re; y[1]=x[1]-im; x[0]+=re; x[1]+=im;
        }
    }
}
int main(void) {
    static uint32_t w[16380];
    static float x[2048],y[2048];
    const float offsets[]={-45000,-12300,0,17400,45000};
    uint32_t seed=7;
    int wrong=0,false_pos=0;
    if(pss_init()) return 2;
    clock_t start=clock();
    for(int t=0;t<40;t++) {
        int pci=0,at=0,sf=t%15%2 ? 5 : 0;
        float hz=0,noise=80;
        if(t<30){
            pci=((seed=seed*1664525u+1013904223u)>>8)%504;
            at=2000+((seed=seed*1664525u+1013904223u)>>8)%13000;
            hz=offsets[t%5];
            noise=150.f/sqrtf(2.f)*powf(10.f,(t<15?-10.f:3.f)/20.f);
        }
        cs_synth_words(w,16380,at,pci,t<30?sf:0,hz,t<30?150:0,noise,&seed);
        struct pss_hit h;
        struct cs_ident id={0};
        int n=cs_decimate(w,16380,0,x),m=cs_decimate(w,16380,8,y);
        pss_search(x,n,CS_SHIFTS_WIDE,&h);
        int hit=cs_identify(x,n,y,m,h.cand[h.best],&id);
        if(t<30) wrong+=!hit || id.pci!=pci || id.sss.sf!=sf || fabsf(id.pss.cfo_hz-hz)>=1500;
        else false_pos+=hit!=0;
    }
    printf("SIM host detector %d/30 correct, %d/10 false positives, %.3f CPU seconds. No RF.\n",
           30-wrong,false_pos,(double)(clock()-start)/CLOCKS_PER_SEC);
    pss_free();
    return wrong||false_pos;
}
