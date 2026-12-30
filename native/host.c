#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <GL/glew.h>
#include <pulse/simple.h>
#include <pulse/error.h>
#include <pulse/pulseaudio.h>
#include <pthread.h>
#include <stdatomic.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Native platform boundary. Simulation state and biological rules live in Blood.
typedef struct { float p[3], n[3]; } Vertex;
typedef struct { float p[3], angle, tilt, size, deform, oxygen, kind; float sin_angle, cos_angle, sin_tilt, cos_tilt, sin_x, cos_x; } Instance;
typedef struct { GLuint vao,vbo,ebo; int count; } Mesh;
static SDL_Window *window;
static SDL_GLContext context;
static GLuint program, ui_program, instance_buffer, line_vao, line_buffer;
static Mesh red, sphere, vessel, distant_red, distant_sphere;
static Instance instances[4096];
static int instance_count, width=1440,height=900, fullscreen=0;
static GLint u_view,u_projection,u_eye,u_time,u_pressure,u_saturation,u_radius,u_mode,u_sustain,u_presence,u_air,u_impact,u_sub,u_objectType,u_glowPass;
static GLint b_texel,b_pass;
static GLint c_bloomStrength,c_exposure,c_vignette,c_pressure,c_time,c_source,c_bloom;
static GLint m_travel,m_spark,m_view,m_projection,m_time,m_pressure,m_flow,m_height;
static GLint q_resolution,q_color,q_textured;
static int requested_frames=0, frame=0, action=0, audio_started=0;
static int show_fps=1, fps_frames=0;
static int settings_open=0,drag_slider=-1;
static double controls[10]={1.,-50.,.7,1.,1.,1.,1.,1.,.28,12.};
static const double control_min[10]={.1,-75.,0.,.4,0.,0.,0.,.3,0.,2.};
static const double control_max[10]={5.,-15.,1.,2.,3.,2.,3.,2.,.8,30.};
static const char *control_names[10]={"Audio sensitivity","Silence gate (dBFS)","Cell density","Cell size","Burst frequency","Particle trails","Bloom strength","Exposure","Vignette","Cell lifetime (seconds)"};
static float audio_activity=0;
double bio_feature(int index);
double bio_setting(int index){return controls[index<0?0:index>9?9:index];}
static float panel_x(void){return fmaxf(12,width-430);}
static float panel_row(void){return fmaxf(28,fminf(48,(height-180)/10.f));}
static void adjust_slider(int index,int mouse_x){float t=fmaxf(0,fminf(1,(mouse_x-panel_x()-22)/356.f));controls[index]=control_min[index]+t*(control_max[index]-control_min[index]);}
static double fps_value=0;
static Uint64 fps_tick=0;
static GLuint scene_fbo,scene_color,scene_depth;
static GLuint bloom_fbo,bloom_texture[4],bloom_program,composite_program,mote_program,screen_vao;
static void cache_uniforms(void) {
    u_view=glGetUniformLocation(program,"view");u_projection=glGetUniformLocation(program,"projection");u_eye=glGetUniformLocation(program,"eye");
    u_time=glGetUniformLocation(program,"time");u_pressure=glGetUniformLocation(program,"pressure");u_saturation=glGetUniformLocation(program,"saturation");
    u_radius=glGetUniformLocation(program,"radius");u_mode=glGetUniformLocation(program,"mode");u_sustain=glGetUniformLocation(program,"sustain");
    u_presence=glGetUniformLocation(program,"presence");u_air=glGetUniformLocation(program,"air");u_impact=glGetUniformLocation(program,"impact");
    u_sub=glGetUniformLocation(program,"sub");u_objectType=glGetUniformLocation(program,"objectType");u_glowPass=glGetUniformLocation(program,"glowPass");
    b_texel=glGetUniformLocation(bloom_program,"texel");b_pass=glGetUniformLocation(bloom_program,"pass");
    c_bloomStrength=glGetUniformLocation(composite_program,"bloomStrength");c_exposure=glGetUniformLocation(composite_program,"exposure");
    c_vignette=glGetUniformLocation(composite_program,"vignette");c_pressure=glGetUniformLocation(composite_program,"pressure");
    c_time=glGetUniformLocation(composite_program,"time");c_source=glGetUniformLocation(composite_program,"source");c_bloom=glGetUniformLocation(composite_program,"bloom");
    m_travel=glGetUniformLocation(mote_program,"travel");m_spark=glGetUniformLocation(mote_program,"spark");
    m_view=glGetUniformLocation(mote_program,"view");m_projection=glGetUniformLocation(mote_program,"projection");
    m_time=glGetUniformLocation(mote_program,"time");m_pressure=glGetUniformLocation(mote_program,"pressure");
    m_flow=glGetUniformLocation(mote_program,"flow");m_height=glGetUniformLocation(mote_program,"height");
    q_resolution=glGetUniformLocation(ui_program,"resolution");q_color=glGetUniformLocation(ui_program,"color");q_textured=glGetUniformLocation(ui_program,"textured");
}
static int bloom_w[4],bloom_h[4];
static int render_w,render_h,scene_w,scene_h,drawable_w,drawable_h;
static float render_scale=.8f;
static double frame_average=.007;
static Uint64 previous_present;
static double measured_frames[4096];
static int measured_count;
static int compare_double(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return (x>y)-(x<y);}
static void scene_target(int w,int h){
    render_w=(int)(w*render_scale);render_h=(int)(h*render_scale);
    if(render_w==scene_w&&render_h==scene_h){glBindFramebuffer(GL_FRAMEBUFFER,scene_fbo);return;}
    scene_w=render_w;scene_h=render_h;
    glBindTexture(GL_TEXTURE_2D,scene_color);glTexImage2D(GL_TEXTURE_2D,0,GL_R11F_G11F_B10F,scene_w,scene_h,0,GL_RGB,GL_FLOAT,NULL);
    for(int i=0;i<4;i++){bloom_w[i]=fmaxf(1,scene_w>>(i+2));bloom_h[i]=fmaxf(1,scene_h>>(i+2));glBindTexture(GL_TEXTURE_2D,bloom_texture[i]);glTexImage2D(GL_TEXTURE_2D,0,GL_R11F_G11F_B10F,bloom_w[i],bloom_h[i],0,GL_RGB,GL_FLOAT,NULL);}
    glBindRenderbuffer(GL_RENDERBUFFER,scene_depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,scene_w,scene_h);
    glBindFramebuffer(GL_FRAMEBUFFER,scene_fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,scene_color,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,scene_depth);
    if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE){fprintf(stderr,"Incomplete scene framebuffer\n");exit(2);}
}
static float camera_x=0,camera_y=0,camera_z=-7,yaw=0,pitch=0,zoom=54,gain=1;
static float now,pressure,sat,radius,view[16],proj[16];
static Uint64 last_tick;
static pthread_t audio_thread;
static pthread_mutex_t audio_lock=PTHREAD_MUTEX_INITIALIZER;
static atomic_int quit_audio=0, audio_state=0, reconnect_audio=0;
static double bands[12],audio_rms;
static Uint64 sample_tick;
static double frame_bands[12],frame_rms,frame_gate;
static Uint64 frame_tick;
static char audio_source[256]="Connecting to system output";
static float lines[8192];
static int line_count;
static TTF_Font *font,*small,*title;

static char *read_file(const char *path) {
    FILE *f=fopen(path,"rb"); if(!f){fprintf(stderr,"Missing asset: %s\n",path);return NULL;}
    fseek(f,0,SEEK_END);long n=ftell(f);if(n<0){fclose(f);return NULL;}rewind(f);char *s=calloc((size_t)n+1,1);if(!s||fread(s,1,(size_t)n,f)!=(size_t)n){free(s);s=NULL;}fclose(f);return s;
}
static GLuint shader(GLenum type,const char *source) {
    GLuint s=glCreateShader(type);glShaderSource(s,1,&source,NULL);glCompileShader(s);
    int ok;glGetShaderiv(s,GL_COMPILE_STATUS,&ok);if(!ok){char log[4096];glGetShaderInfoLog(s,sizeof(log),NULL,log);fprintf(stderr,"Shader: %s\n",log);glDeleteShader(s);return 0;}return s;
}
static GLuint make_program(const char *vs,const char *fs) {
    GLuint v=shader(GL_VERTEX_SHADER,vs),f=shader(GL_FRAGMENT_SHADER,fs);if(!v||!f)return 0;
    GLuint p=glCreateProgram();glAttachShader(p,v);glAttachShader(p,f);glLinkProgram(p);glDeleteShader(v);glDeleteShader(f);
    int ok;glGetProgramiv(p,GL_LINK_STATUS,&ok);if(!ok){char log[4096];glGetProgramInfoLog(p,sizeof(log),NULL,log);fprintf(stderr,"Link: %s\n",log);return 0;}return p;
}
static GLuint asset_program(const char *vertex,const char *fragment){char *v=read_file(vertex),*f=read_file(fragment);if(!v||!f){free(v);free(f);return 0;}GLuint p=make_program(v,f);free(v);free(f);return p;}
static void lighting_composite(int w,int h){
    glDisable(GL_DEPTH_TEST);glDisable(GL_BLEND);glBindVertexArray(screen_vao);glActiveTexture(GL_TEXTURE0);
    glBindFramebuffer(GL_FRAMEBUFFER,bloom_fbo);glUseProgram(bloom_program);
    for(int i=0;i<4;i++){
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,bloom_texture[i],0);glViewport(0,0,bloom_w[i],bloom_h[i]);
        glBindTexture(GL_TEXTURE_2D,i?bloom_texture[i-1]:scene_color);glUniform2f(b_texel,1.f/(i?bloom_w[i-1]:scene_w),1.f/(i?bloom_h[i-1]:scene_h));glUniform1i(b_pass,i?1:0);glDrawArrays(GL_TRIANGLES,0,3);
    }
    glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);
    for(int i=3;i>0;i--){glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,bloom_texture[i-1],0);glViewport(0,0,bloom_w[i-1],bloom_h[i-1]);glBindTexture(GL_TEXTURE_2D,bloom_texture[i]);glUniform2f(b_texel,1.f/bloom_w[i],1.f/bloom_h[i]);glUniform1i(b_pass,2);glDrawArrays(GL_TRIANGLES,0,3);}
    glDisable(GL_BLEND);glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(0,0,w,h);glUseProgram(composite_program);
    glUniform1f(c_bloomStrength,controls[6]);glUniform1f(c_exposure,controls[7]);glUniform1f(c_vignette,controls[8]);
    glBindTexture(GL_TEXTURE_2D,scene_color);glUniform1i(c_source,0);glActiveTexture(GL_TEXTURE1);glBindTexture(GL_TEXTURE_2D,bloom_texture[0]);glUniform1i(c_bloom,1);glUniform1f(c_pressure,pressure);glUniform1f(c_time,now);glDrawArrays(GL_TRIANGLES,0,3);glActiveTexture(GL_TEXTURE0);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
}
static void mesh_upload(Mesh *m,Vertex *v,int nv,unsigned *indices,int ni) {
    glGenVertexArrays(1,&m->vao);glBindVertexArray(m->vao);
    glGenBuffers(1,&m->vbo);glBindBuffer(GL_ARRAY_BUFFER,m->vbo);glBufferData(GL_ARRAY_BUFFER,nv*sizeof(Vertex),v,GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)0);
    glEnableVertexAttribArray(1);glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)(3*sizeof(float)));
    glGenBuffers(1,&m->ebo);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,m->ebo);glBufferData(GL_ELEMENT_ARRAY_BUFFER,ni*sizeof(unsigned),indices,GL_STATIC_DRAW);m->count=ni;
    glBindBuffer(GL_ARRAY_BUFFER,instance_buffer);
    glEnableVertexAttribArray(2);glVertexAttribPointer(2,3,GL_FLOAT,GL_FALSE,sizeof(Instance),(void*)0);glVertexAttribDivisor(2,1);
    glEnableVertexAttribArray(3);glVertexAttribPointer(3,4,GL_FLOAT,GL_FALSE,sizeof(Instance),(void*)(3*sizeof(float)));glVertexAttribDivisor(3,1);
    glEnableVertexAttribArray(4);glVertexAttribPointer(4,2,GL_FLOAT,GL_FALSE,sizeof(Instance),(void*)(7*sizeof(float)));glVertexAttribDivisor(4,1);
    glEnableVertexAttribArray(5);glVertexAttribPointer(5,4,GL_FLOAT,GL_FALSE,sizeof(Instance),(void*)(9*sizeof(float)));glVertexAttribDivisor(5,1);
    glEnableVertexAttribArray(6);glVertexAttribPointer(6,2,GL_FLOAT,GL_FALSE,sizeof(Instance),(void*)(13*sizeof(float)));glVertexAttribDivisor(6,1);
}
static void cell_point(float t,float a,int kind,float *p) {
    float r=sinf(t);p[0]=r*cosf(a);p[1]=r*sinf(a);
    p[2]=kind?cosf(t):cosf(t)*(.19f+.85f*r*r-.45f*r*r*r*r);
}
static void make_cell(Mesh *m,int kind,int U,int V) {
    Vertex vertices[(U+1)*(V+1)];unsigned idx[U*V*6];int k=0;
    for(int j=0;j<=V;j++)for(int i=0;i<=U;i++){
        float t=.0001f+(M_PI-.0002f)*j/V,a=2*M_PI*i/U,p[3],pt[3],pa[3];cell_point(t,a,kind,p);cell_point(t+.001,a,kind,pt);cell_point(t,a+.001,kind,pa);
        Vertex *v=&vertices[j*(U+1)+i];memcpy(v->p,p,sizeof(p));float x[3],y[3];for(int n=0;n<3;n++){x[n]=pt[n]-p[n];y[n]=pa[n]-p[n];}
        v->n[0]=x[1]*y[2]-x[2]*y[1];v->n[1]=x[2]*y[0]-x[0]*y[2];v->n[2]=x[0]*y[1]-x[1]*y[0];float l=sqrtf(v->n[0]*v->n[0]+v->n[1]*v->n[1]+v->n[2]*v->n[2]);for(int n=0;n<3;n++)v->n[n]/=fmaxf(l,1e-10);
    }
    for(int j=0;j<V;j++)for(int i=0;i<U;i++){unsigned a=j*(U+1)+i,b=a+U+1;idx[k++]=a;idx[k++]=b;idx[k++]=a+1;idx[k++]=a+1;idx[k++]=b;idx[k++]=b+1;}
    mesh_upload(m,vertices,(U+1)*(V+1),idx,k);
}
static void make_vessel(void) {
    enum { U=96,V=180 };Vertex *v=calloc((U+1)*(V+1),sizeof(Vertex));unsigned *idx=calloc(U*V*6,sizeof(unsigned));int k=0;
    for(int j=0;j<=V;j++)for(int i=0;i<=U;i++){float a=2*M_PI*i/U;Vertex *p=&v[j*(U+1)+i];p->p[0]=cosf(a);p->p[1]=sinf(a);p->p[2]=-20+j*1.2;p->n[0]=-cosf(a);p->n[1]=-sinf(a);}
    for(int j=0;j<V;j++)for(int i=0;i<U;i++){unsigned a=j*(U+1)+i,b=a+U+1;idx[k++]=a;idx[k++]=b;idx[k++]=a+1;idx[k++]=a+1;idx[k++]=b;idx[k++]=b+1;}
    mesh_upload(&vessel,v,(U+1)*(V+1),idx,k);free(v);free(idx);
}
static void server_info(pa_context *c,const pa_server_info *i,void *data) {
    (void)c;if(i&&i->default_sink_name)snprintf(data,256,"%s.monitor",i->default_sink_name);
}
static int default_monitor(char *name) {
    pa_mainloop *m=pa_mainloop_new();pa_context *c=pa_context_new(pa_mainloop_get_api(m),"Blodilizer source discovery");int success=0;
    if(pa_context_connect(c,NULL,PA_CONTEXT_NOAUTOSPAWN,NULL)<0)goto done;
    for(int i=0;i<300;i++){pa_mainloop_iterate(m,0,NULL);pa_context_state_t s=pa_context_get_state(c);if(s==PA_CONTEXT_READY){success=1;break;}if(!PA_CONTEXT_IS_GOOD(s))break;SDL_Delay(2);}
    if(success){pa_operation *op=pa_context_get_server_info(c,server_info,name);if(op){while(pa_operation_get_state(op)==PA_OPERATION_RUNNING){pa_mainloop_iterate(m,0,NULL);SDL_Delay(1);}pa_operation_unref(op);}else success=0;}
done:pa_context_disconnect(c);pa_context_unref(c);pa_mainloop_free(m);return success&&name[0];
}
static float fft_window[1024],fft_tw_re[512],fft_tw_im[512];
static void audio_tables_init(void){
    for(int i=0;i<1024;i++)fft_window[i]=.5f-.5f*cosf(2.f*(float)M_PI*i/1023.f);
    for(int k=0;k<512;k++){float a=-2.f*(float)M_PI*k/1024.f;fft_tw_re[k]=cosf(a);fft_tw_im[k]=sinf(a);}
}
static void fft(float *re,float *im,int n) {
    for(int i=1,j=0;i<n;i++){int bit=n>>1;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j){float a=re[i];re[i]=re[j];re[j]=a;a=im[i];im[i]=im[j];im[j]=a;}}
    for(int len=2;len<=n;len*=2){int half=len/2,step=n/len;for(int i=0;i<n;i+=len){for(int j=0;j<half;j++){int p=i+j,q=p+half,tw=j*step;float wr=fft_tw_re[tw],wi=fft_tw_im[tw];float r=re[q]*wr-im[q]*wi,s=re[q]*wi+im[q]*wr;re[q]=re[p]-r;im[q]=im[p]-s;re[p]+=r;im[p]+=s;}}}
}
#include "rhythm.h"
static void audio_cleanup(void *arg){pa_simple **stream=arg;if(*stream){pa_simple_free(*stream);*stream=NULL;}}
static void *capture_audio(void *unused) {
    (void)unused;pa_simple *stream=NULL;char source[256]="";Rhythm rhythm={0};int blocks=0;int log_enabled=getenv("BLODILIZER_AUDIO_LOG")!=NULL;audio_tables_init();
    pthread_cleanup_push(audio_cleanup,&stream);
    while(!atomic_load(&quit_audio)){
        if(!stream){char selected[256]="";if(!default_monitor(selected)){atomic_store(&audio_state,-1);SDL_Delay(500);continue;}
            pa_sample_spec spec={PA_SAMPLE_FLOAT32LE,48000,1};pa_buffer_attr attr={.maxlength=16384,.tlength=(uint32_t)-1,.prebuf=(uint32_t)-1,.minreq=(uint32_t)-1,.fragsize=4096};int error;
            stream=pa_simple_new(NULL,"Blodilizer",PA_STREAM_RECORD,selected,"System playback analysis",&spec,NULL,&attr,&error);
            if(!stream){fprintf(stderr,"Audio: %s\n",pa_strerror(error));atomic_store(&audio_state,-1);SDL_Delay(500);continue;}
            snprintf(source,sizeof(source),"%s",selected);pthread_mutex_lock(&audio_lock);snprintf(audio_source,sizeof(audio_source),"%s",selected);pthread_mutex_unlock(&audio_lock);atomic_store(&audio_state,1);
        }
        float samples[1024],re[1024],im[1024]={0};int error;if(pa_simple_read(stream,samples,sizeof(samples),&error)<0){pa_simple_free(stream);stream=NULL;atomic_store(&audio_state,-1);continue;}
        double rms=0;for(int i=0;i<1024;i++){if(!isfinite(samples[i]))samples[i]=0;rms+=samples[i]*samples[i];re[i]=samples[i]*fft_window[i];}rms=sqrt(rms/1024);fft(re,im,1024);
        analyze(&rhythm,re,im,rms);
        if(log_enabled && blocks%94==93)
            fprintf(stderr,"Audio BPM %.1f  sub %.2f bass %.2f low-mid %.2f mid %.2f presence %.2f air %.2f\n",
                rhythm.out[9],rhythm.out[5],rhythm.out[0],rhythm.out[6],rhythm.out[1],rhythm.out[7],rhythm.out[8]);
        pthread_setcancelstate(PTHREAD_CANCEL_DISABLE,NULL);
        pthread_mutex_lock(&audio_lock);
        memcpy(bands,rhythm.out,sizeof bands);
        audio_rms=rms;sample_tick=SDL_GetTicks64();
        pthread_mutex_unlock(&audio_lock);
        pthread_setcancelstate(PTHREAD_CANCEL_ENABLE,NULL);
        if(++blocks%1400==0||atomic_exchange(&reconnect_audio,0)){char selected[256]="";if(default_monitor(selected)&&strcmp(selected,source)){pa_simple_free(stream);stream=NULL;}}
    }
    pthread_cleanup_pop(0);
    if (stream) { pa_simple_free(stream); }
    return NULL;
}

static void perspective(float *m,float fov,float aspect,float near,float far){memset(m,0,16*sizeof(float));float f=1/tanf(fov*M_PI/360);m[0]=f/aspect;m[5]=f;m[10]=(far+near)/(near-far);m[11]=-1;m[14]=2*far*near/(near-far);}
static void view_matrix(void){float cy=cosf(yaw),sy=sinf(yaw),cp=cosf(pitch),sp=sinf(pitch);float right[3]={-cy,0,sy},up[3]={-sy*sp,cp,-cy*sp},back[3]={-sy*cp,-sp,-cy*cp};memset(view,0,sizeof(view));for(int i=0;i<3;i++){view[i*4]=right[i];view[i*4+1]=up[i];view[i*4+2]=back[i];}view[12]=-(right[0]*camera_x+right[2]*camera_z);view[13]=-(up[0]*camera_x+up[1]*camera_y+up[2]*camera_z);view[14]=-(back[0]*camera_x+back[1]*camera_y+back[2]*camera_z);view[15]=1;}
static void draw_instances(Mesh *m,Instance *data,int n,int type){if(n==0)return;glBindVertexArray(m->vao);glBindBuffer(GL_ARRAY_BUFFER,instance_buffer);glBufferData(GL_ARRAY_BUFFER,n*sizeof(Instance),data,GL_STREAM_DRAW);glUniform1i(u_objectType,type);glDrawElementsInstanced(GL_TRIANGLES,m->count,GL_UNSIGNED_INT,0,n);}
static void set_rotation(Instance *i){
    i->sin_angle=sinf(i->angle);i->cos_angle=cosf(i->angle);
    i->sin_tilt=sinf(i->tilt);i->cos_tilt=cosf(i->tilt);
    float rx=.3f+i->angle*.27f;i->sin_x=sinf(rx);i->cos_x=cosf(rx);
}

// Minimal immediate overlay. Text textures are cached; simulation never waits on font rasterization.
typedef struct { char text[256]; GLuint texture; int w,h,size; } Text;
static Text text_cache[256];static int text_count;
static void quad(float x,float y,float w,float h,float r,float g,float b,float a,GLuint texture){
    float v[]={x,y,0,0,x+w,y,1,0,x+w,y+h,1,1,x,y,0,0,x+w,y+h,1,1,x,y+h,0,1};
    glUseProgram(ui_program);glUniform2f(q_resolution,width,height);glUniform4f(q_color,r,g,b,a);glUniform1i(q_textured,texture!=0);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,texture);
    glBindVertexArray(line_vao);glBindBuffer(GL_ARRAY_BUFFER,line_buffer);glBufferData(GL_ARRAY_BUFFER,sizeof(v),v,GL_STREAM_DRAW);glDrawArrays(GL_TRIANGLES,0,6);
}
static void text(float x,float y,const char *s,int size,float r,float g,float b,float alpha){
    if (!font || !*s) { return; }
    Text *t = NULL;
    for (int i = 0; i < text_count; i++) {
        if (text_cache[i].size == size && !strcmp(text_cache[i].text, s)) { t = &text_cache[i]; break; }
    }
    if (!t) {
        static int text_evict = 0;
        int slot = text_count < 256 ? text_count++ : (text_evict++ & 255);
        t = &text_cache[slot];
        if (t->texture) { glDeleteTextures(1, &t->texture); }
        snprintf(t->text, sizeof(t->text), "%s", s);
        t->size = size;
        TTF_Font *f = size == 0 ? small : size == 2 ? title : font;
        SDL_Color white = {255, 255, 255, 255};
        SDL_Surface *raw = TTF_RenderUTF8_Blended(f, s, white);
        if (!raw) { return; }
        SDL_Surface *surface = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_ABGR8888, 0);
        SDL_FreeSurface(raw);
        if (!surface) { return; }
        t->w = surface->w;
        t->h = surface->h;
        glGenTextures(1, &t->texture);
        glBindTexture(GL_TEXTURE_2D, t->texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, t->w, t->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        SDL_FreeSurface(surface);
    }
    quad(x,y,t->w,t->h,r,g,b,alpha,t->texture);
}
static void settings_panel(void){
    if(!settings_open)return;
    float x=panel_x(),row=panel_row(),bottom=168+10*row;
    quad(x,48,408,bottom-48,.025,.018,.025,.96,0);
    text(x+22,65,"STREAM CONTROLS",1,.95,.82,.7,1);double bpm=bio_feature(9);
    char tempo[32]="Finding beat";
    if(bpm>0)snprintf(tempo,sizeof tempo,"%.0f BPM",bpm);
    text(x+194,69,tempo,0,1,.58,.36,1);
    text(x+292,69,"F3  close",0,.7,.6,.55,1);
    int mx,my;Uint32 buttons=SDL_GetMouseState(&mx,&my);(void)buttons;
    for(int i=0;i<10;i++){
        float y=110+i*row,t=(controls[i]-control_min[i])/(control_max[i]-control_min[i]);
        char value[48];snprintf(value,sizeof(value),i==1?"%.0f dB":i==9?"%.1f s":"%.2f",controls[i]);
        text(x+22,y,control_names[i],0,.83,.78,.74,1);text(x+308,y,value,0,1.,.65,.4,1);
        quad(x+22,y+25,356,3,.17,.12,.13,1,0);quad(x+22,y+25,356*t,3,.85,.32,.12,1,0);
        int hover=mx>x+16&&mx<x+394&&my>y&&my<y+row;
        quad(x+18+356*t,y+20,9,13,hover||drag_slider==i?1.:.85,.6,.38,1,0);
    }
    quad(x+22,120+10*row,166,32,.16,.08,.06,1,0);text(x+35,127+10*row,"Reset to defaults",0,.95,.8,.68,1);
    double rms=bio_feature(4);char status[96];snprintf(status,sizeof(status),"%s  /  INPUT %.0f dBFS",bio_feature(2)>0?"AUDIO ACTIVE":"BELOW GATE",20*log10(fmax(rms,1e-8)));text(x+202,129+10*row,status,0,.68,.64,.6,1);
}
static void screenshot(void){int w,h;SDL_GL_GetDrawableSize(window,&w,&h);unsigned char *pixels=malloc(w*h*3),*flipped=malloc(w*h*3);glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels);for(int y=0;y<h;y++)memcpy(flipped+y*w*3,pixels+(h-1-y)*w*3,w*3);SDL_Surface *s=SDL_CreateRGBSurfaceWithFormatFrom(flipped,w,h,24,w*3,SDL_PIXELFORMAT_RGB24);char path[256];const char *out=getenv("BLODILIZER_CAPTURE");if(out)snprintf(path,sizeof(path),"%s",out);else snprintf(path,sizeof(path),"blodilizer-%llu.bmp",(unsigned long long)SDL_GetTicks64());SDL_SaveBMP(s,path);fprintf(stderr,"Captured %s\n",path);SDL_FreeSurface(s);free(pixels);free(flipped);}

int bio_open(void){
    // GLEW uses GLX: override inherited Wayland selection to use XWayland.
    SDL_setenv("SDL_VIDEODRIVER","x11",1);
    if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)<0){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;}
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,3);SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER,1);SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,0);
    window=SDL_CreateWindow("Blodilizer — a living bloodstream",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI);
    if(!window){SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS,0);window=SDL_CreateWindow("Blodilizer",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width,height,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE);}
    if(!window){fprintf(stderr,"Window: %s\n",SDL_GetError());return 1;}context=SDL_GL_CreateContext(window);if(!context){fprintf(stderr,"OpenGL: %s\n",SDL_GetError());return 1;}
    glewExperimental=GL_TRUE;GLenum glew_status=glewInit();if(glew_status!=GLEW_OK){fprintf(stderr,"OpenGL loader: %s\n",glewGetErrorString(glew_status));return 1;}glGetError();SDL_GL_SetSwapInterval(0);
    glGenFramebuffers(1,&scene_fbo);glGenTextures(1,&scene_color);glBindTexture(GL_TEXTURE_2D,scene_color);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glGenRenderbuffers(1,&scene_depth);
    glGenFramebuffers(1,&bloom_fbo);glGenTextures(4,bloom_texture);glGenVertexArrays(1,&screen_vao);
    for(int i=0;i<4;i++){glBindTexture(GL_TEXTURE_2D,bloom_texture[i]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
    bloom_program=asset_program("assets/screen.vert","assets/bloom.frag");composite_program=asset_program("assets/screen.vert","assets/composite.frag");mote_program=asset_program("assets/motes.vert","assets/motes.frag");if(!bloom_program||!composite_program||!mote_program)return 1;
    char *vs=read_file("assets/cell.vert"),*fs=read_file("assets/cell.frag");if(!vs||!fs)return 1;program=make_program(vs,fs);free(vs);free(fs);if(!program)return 1;
    ui_program=make_program("#version 330 core\nlayout(location=0) in vec4 vertex;uniform vec2 resolution;out vec2 uv;void main(){uv=vertex.zw;gl_Position=vec4(vertex.x/resolution.x*2.-1.,1.-vertex.y/resolution.y*2.,0,1);}","#version 330 core\nin vec2 uv;out vec4 frag;uniform vec4 color;uniform sampler2D image;uniform bool textured;void main(){frag=color*(textured?texture(image,uv):vec4(1));}");
    if (!ui_program) { return 1; }
    cache_uniforms();
    glGenBuffers(1,&instance_buffer);make_cell(&red,0,32,16);make_cell(&sphere,1,20,12);make_cell(&distant_red,0,12,8);make_cell(&distant_sphere,1,8,6);make_vessel();glGenVertexArrays(1,&line_vao);glGenBuffers(1,&line_buffer);
    glBindVertexArray(line_vao);glBindBuffer(GL_ARRAY_BUFFER,line_buffer);glEnableVertexAttribArray(0);glVertexAttribPointer(0,4,GL_FLOAT,GL_FALSE,4*sizeof(float),0);
    if(TTF_Init()==0){const char *path="/usr/share/fonts/noto/NotoSans-Regular.ttf";if(access(path,R_OK))path="/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";font=TTF_OpenFont(path,16);small=TTF_OpenFont(path,12);title=TTF_OpenFont(path,28);}
    if(!font)fprintf(stderr,"Font: %s\n",TTF_GetError());
    atomic_store(&quit_audio,0);if(pthread_create(&audio_thread,NULL,capture_audio,NULL)==0)audio_started=1;
    if(getenv("BLODILIZER_FULLSCREEN")){fullscreen=1;SDL_SetWindowFullscreen(window,SDL_WINDOW_FULLSCREEN_DESKTOP);}
    const char *frames=getenv("BLODILIZER_FRAMES");if(frames)requested_frames=atoi(frames);const char *mode=getenv("BLODILIZER_MODE");if(mode)action=atoi(mode)+1;
    last_tick=SDL_GetPerformanceCounter();fprintf(stderr,"Blodilizer | Blood 0.0.28 | %s\n",glGetString(GL_RENDERER));return 0;
}
int bio_poll(void){
    int result=action;action=0;SDL_Event e;while(SDL_PollEvent(&e)){
        if(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_F3){settings_open=!settings_open;drag_slider=-1;}
        if(settings_open&&e.type==SDL_MOUSEBUTTONDOWN&&e.button.button==SDL_BUTTON_LEFT){
            float x=panel_x(),row=panel_row();int index=(int)floorf((e.button.y-110)/row);
            if(e.button.x>x+16&&e.button.x<x+394&&index>=0&&index<10){drag_slider=index;adjust_slider(index,e.button.x);continue;}
            if(e.button.x>x+20&&e.button.x<x+190&&e.button.y>120+row*10&&e.button.y<156+row*10){double defaults[10]={1.,-50.,.7,1.,1.,1.,1.,1.,.28,12.};memcpy(controls,defaults,sizeof(controls));continue;}
        }
        if(e.type==SDL_MOUSEBUTTONUP)drag_slider=-1;
        if(settings_open&&e.type==SDL_MOUSEMOTION&&drag_slider>=0){adjust_slider(drag_slider,e.motion.x);continue;}
        if(settings_open&&(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEWHEEL||e.type==SDL_MOUSEMOTION))continue;
        if(e.type==SDL_KEYDOWN&&!e.key.repeat&&e.key.keysym.sym==SDLK_F2)show_fps=!show_fps;
        if(e.type==SDL_QUIT)result=-1;
        if(e.type==SDL_KEYDOWN&&!e.key.repeat){SDL_Keycode k=e.key.keysym.sym;if(k==SDLK_ESCAPE)result=-1;if(k>=SDLK_1&&k<=SDLK_5)result=k-SDLK_1+1;if(k==SDLK_SPACE)result=10;if(k==SDLK_F11||k==SDLK_f){fullscreen=!fullscreen;SDL_SetWindowFullscreen(window,fullscreen?SDL_WINDOW_FULLSCREEN_DESKTOP:0);}if(k==SDLK_r){camera_x=camera_y=yaw=pitch=0;camera_z=-7;zoom=54;}if(k==SDLK_EQUALS||k==SDLK_PLUS)gain=fminf(4,gain+.25);if(k==SDLK_MINUS)gain=fmaxf(.25,gain-.25);if(k==SDLK_m)atomic_store(&reconnect_audio,1);if(k==SDLK_F9)screenshot();}
        if(e.type==SDL_MOUSEWHEEL)zoom=fmaxf(25,fminf(85,zoom-e.wheel.y*2));
        if(e.type==SDL_MOUSEMOTION&&(e.motion.state&SDL_BUTTON_RMASK)){yaw+=e.motion.xrel*.003;pitch=fmaxf(-1.1,fminf(1.1,pitch-e.motion.yrel*.003));}
    }
    if (requested_frames && frame >= requested_frames) { return -1; }
    return result;
}
double bio_elapsed(void){Uint64 tick=SDL_GetPerformanceCounter();double dt=(double)(tick-last_tick)/SDL_GetPerformanceFrequency();last_tick=tick;const Uint8 *k=SDL_GetKeyboardState(NULL);float s=fmin(dt,.05)*7;camera_x+=(k[SDL_SCANCODE_D]-k[SDL_SCANCODE_A])*s;camera_y+=(k[SDL_SCANCODE_E]-k[SDL_SCANCODE_Q])*s;camera_z+=(k[SDL_SCANCODE_W]-k[SDL_SCANCODE_S])*s;camera_x=fmaxf(-11,fminf(11,camera_x));camera_y=fmaxf(-11,fminf(11,camera_y));return dt;}
void bio_snapshot(void){
    pthread_mutex_lock(&audio_lock);
    memcpy(frame_bands,bands,sizeof frame_bands);
    frame_rms=audio_rms;frame_tick=sample_tick;
    pthread_mutex_unlock(&audio_lock);
    frame_gate=pow(10.,controls[1]/20.);
}
double bio_feature(int index){
    if(SDL_GetTicks64()-frame_tick>250)return 0;
    int slot=index<0?0:index>11?11:index;
    double rms=frame_rms,v=frame_bands[slot];
    if(index==4)return rms*gain*controls[0];
    if(rms<frame_gate)return 0;
    return index==9?v:fmin(1,v*gain*controls[0]);
}
void bio_begin(double t,double p,double o,double r,int mode){
    audio_activity+=(bio_feature(2)-audio_activity)*fmin(1.,frame_average*10.);
    SDL_GL_GetDrawableSize(window,&drawable_w,&drawable_h);scene_target(drawable_w,drawable_h);
    now=t;pressure=p;sat=o;radius=r;instance_count=0;line_count=0;SDL_GetWindowSize(window,&width,&height);glViewport(0,0,render_w,render_h);glClearColor(.027,.007,.012,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glEnable(GL_DEPTH_TEST);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glUseProgram(program);view_matrix();perspective(proj,zoom,(float)drawable_w/drawable_h,.12,230);glUniformMatrix4fv(u_view,1,GL_FALSE,view);glUniformMatrix4fv(u_projection,1,GL_FALSE,proj);glUniform3f(u_eye,camera_x,camera_y,camera_z);glUniform1f(u_time,now);glUniform1f(u_pressure,pressure);glUniform1f(u_saturation,sat);glUniform1f(u_radius,radius);glUniform1i(u_mode,mode);
    glUniform1f(u_sustain,bio_feature(11));
    glUniform1f(u_presence,bio_feature(7));glUniform1f(u_air,bio_feature(8));
    glUniform1f(u_impact,bio_feature(3));glUniform1f(u_sub,bio_feature(5));
    Instance wall = {{0,0,0},0,0,1,0,o,0, 0,0,0,0,0,0};
    draw_instances(&vessel,&wall,1,1);
}
void bio_cell(double x,double y,double z,double angle,double tilt,double size,double deform,double oxygen,int kind){if(instance_count>=4096)return;Instance *i=&instances[instance_count++];*i=(Instance){{x,y,z},angle,tilt,size*controls[3],deform,oxygen,kind,0,0,0,0,0,0};set_rotation(i);}
void bio_fiber(double x,double y,double z,double xx,double yy,double zz,double strength){if(line_count+12>=8192)return;float v[]={x,y,z,strength,xx,yy,zz,strength};memcpy(lines+line_count,v,sizeof(v));line_count+=8;}
void bio_finish(double flow,double oxygen,double clot,int count,int mode,int paused){
    (void)oxygen; (void)clot; (void)count; (void)mode; (void)paused;
    static Instance group[4096];
    static unsigned char inst_lod[4096];
    int bucket_count[2][5] = {{0}};
    int bucket_offset[2][5] = {{0}};
    for (int i = 0; i < instance_count; i++) {
        int k = (int)instances[i].kind;
        if (k < 0 || k >= 5) { inst_lod[i] = 2; continue; }
        float dx = instances[i].p[0] - camera_x;
        float dy = instances[i].p[1] - camera_y;
        float dz = instances[i].p[2] - camera_z;
        float dist2 = fmaxf(dx * dx + dy * dy + dz * dz, 0.01f);
        float sz = instances[i].size;
        unsigned char lod = (sz * sz < 0.001225f * dist2) ? 1 : 0;
        inst_lod[i] = lod;
        bucket_count[lod][k]++;
    }
    int total = 0;
    for (int lod = 0; lod < 2; lod++) {
        for (int k = 0; k < 5; k++) {
            bucket_offset[lod][k] = total;
            total += bucket_count[lod][k];
        }
    }
    int cursor[2][5];
    memcpy(cursor, bucket_offset, sizeof cursor);
    for (int i = 0; i < instance_count; i++) {
        unsigned char lod = inst_lod[i];
        if (lod > 1) continue;
        int k = (int)instances[i].kind;
        group[cursor[lod][k]++] = instances[i];
    }
    for (int lod = 0; lod < 2; lod++) {
        for (int k = 0; k < 5; k++) {
            draw_instances(k == 0 ? (lod ? &distant_red : &red) : (lod ? &distant_sphere : &sphere),
                           group + bucket_offset[lod][k], bucket_count[lod][k], 0);
        }
    }
    // Additive translucent membrane shells create a soft halo outside each silhouette.
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
    glUniform1i(u_glowPass,1);
    float glow_far = camera_z + 65.0f;
    int glow_count[4] = {0};
    int glow_offset[4] = {0};
    for (int i = 0; i < instance_count; i++) {
        int k = (int)instances[i].kind;
        if (k >= 0 && k < 4 && instances[i].p[2] < glow_far) glow_count[k]++;
    }
    int glow_total = 0;
    for (int k = 0; k < 4; k++) { glow_offset[k] = glow_total; glow_total += glow_count[k]; }
    int glow_cursor[4];
    memcpy(glow_cursor, glow_offset, sizeof glow_cursor);
    for (int i = 0; i < instance_count; i++) {
        int k = (int)instances[i].kind;
        if (k >= 0 && k < 4 && instances[i].p[2] < glow_far) {
            int dst = glow_cursor[k]++;
            group[dst] = instances[i];
            group[dst].size *= 1.05f;
        }
    }
    for (int k = 0; k < 4; k++) {
        draw_instances(k == 0 ? &distant_red : &distant_sphere, group + glow_offset[k], glow_count[k], 0);
    }
    glUniform1i(u_glowPass,0);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    // Fibrin segments use elongated cellular meshes with the same depth and material model.
    // Compute orthonormal rotation terms directly from direction vector (no atan2/sin/cos).
    int fibers = 0;
    for (int i = 0; i < line_count; i += 8) {
        float dx = lines[i+4] - lines[i], dy = lines[i+5] - lines[i+1], dz = lines[i+6] - lines[i+2];
        float horiz2 = dx*dx + dy*dy;
        float horiz = sqrtf(horiz2);
        float len = sqrtf(horiz2 + dz*dz);
        float sa = horiz > 1e-6f ? dy / horiz : 0.0f;
        float ca = horiz > 1e-6f ? dx / horiz : 1.0f;
        float st = len > 1e-6f ? horiz / len : 0.0f;
        float ct = len > 1e-6f ? dz / len : 1.0f;
        Instance *f = &group[fibers++];
        *f = (Instance){
            {(lines[i] + lines[i+4]) * .5f, (lines[i+1] + lines[i+5]) * .5f, (lines[i+2] + lines[i+6]) * .5f},
            0.0f, 0.0f, len * .5f, 0.0f, lines[i+3], 5.0f,
            sa, ca, st, ct, 0.0f, 1.0f
        };
    }
    draw_instances(&distant_sphere, group, fibers, 0);
    static double travel,last_time;
    travel+=fmax(0,now-last_time)*(3.+flow*.75);last_time=now;
    // Analytic GPU particles: six fading samples form each short plasma trail.
    glUseProgram(mote_program);glBindVertexArray(screen_vao);glEnable(GL_PROGRAM_POINT_SIZE);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE);glDepthMask(GL_FALSE);
    glUniform1f(m_travel,fmod(travel,150.));
    glUniform1f(m_spark,bio_feature(8));
    glUniformMatrix4fv(m_view,1,GL_FALSE,view);glUniformMatrix4fv(m_projection,1,GL_FALSE,proj);glUniform1f(m_time,now);glUniform1f(m_pressure,pressure);glUniform1f(m_flow,flow);glUniform1f(m_height,render_h);glDrawArrays(GL_POINTS,0,bio_feature(2)>0?(int)(1152*controls[5]*audio_activity):0);glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    lighting_composite(drawable_w,drawable_h);
    Uint64 tick=SDL_GetPerformanceCounter();if(!fps_tick)fps_tick=tick;fps_frames++;
    double fps_elapsed=(double)(tick-fps_tick)/SDL_GetPerformanceFrequency();
    if(fps_elapsed>=.5){fps_value=fps_frames/fps_elapsed;fps_frames=0;fps_tick=tick;}
    if(show_fps){char label[32];snprintf(label,sizeof(label),"%.0f FPS",fps_value);quad(width-112,16,96,30,.025,.018,.022,.65,0);text(width-100,22,label,0,.9,.86,.78,1);}
    settings_panel();
    frame++;if(requested_frames&&frame==requested_frames&&getenv("BLODILIZER_CAPTURE"))screenshot();SDL_GL_SwapWindow(window);
    Uint64 presented=SDL_GetPerformanceCounter();
    if(previous_present){double seconds=(double)(presented-previous_present)/SDL_GetPerformanceFrequency();frame_average=frame_average*.94+seconds*.06;if(frame>120&&measured_count<4096)measured_frames[measured_count++]=seconds;
        if(frame%45==0){if(frame_average>.0085)render_scale=fmaxf(.4f,render_scale-.05f);else if(frame_average<.0055)render_scale=fminf(1.f,render_scale+.025f);}}
    previous_present=presented;
    if(requested_frames&&frame==requested_frames&&measured_count){double frame_total=0;for(int i=0;i<measured_count;i++)frame_total+=measured_frames[i];qsort(measured_frames,measured_count,sizeof(double),compare_double);fprintf(stderr,"PERF frames=%d avg_fps=%.1f p99_ms=%.2f worst_ms=%.2f scale=%.2f\n",measured_count,measured_count/frame_total,measured_frames[(int)((measured_count-1)*.99)]*1000,measured_frames[measured_count-1]*1000,render_scale);}
}

void bio_close(void){atomic_store(&quit_audio,1);if(audio_started){pthread_cancel(audio_thread);pthread_join(audio_thread,NULL);}if(font)TTF_CloseFont(font);if(small)TTF_CloseFont(small);if(title)TTF_CloseFont(title);TTF_Quit();if(context)SDL_GL_DeleteContext(context);if(window)SDL_DestroyWindow(window);SDL_Quit();}
