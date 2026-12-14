// Latitude film compositor, C++17
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <vector>
#include <string>
#include <fstream>
#include <png.h>
#include <jpeglib.h>
#ifdef __APPLE__
#include <dispatch/dispatch.h>
#endif
using namespace std;
constexpr int W=1920,H=1080,HW=W/2,HH=H/2;
using U=unsigned char;
using C=float __attribute__((ext_vector_type(4)));
float sat(float x){return min(1.f,max(0.f,x));}
float ease(float t){t=sat(t);return t*t*(3-2*t);}
float sq(float t){return t*t;}
C mix(C a,C b,float t){return a+(b-a)*t;}
float luma(C a){return .25*a[0]+.66*a[1]+.09*a[2];}
float gap(C a,C b){C d=a-b;return fabsf(d[0])+fabsf(d[1])+fabsf(d[2]);}
unsigned hash32(unsigned i){i^=i>>15;i*=0x735a2d97U;i^=i>>13;i*=0xd168aae1U;return i^(i>>16);}
float rnd(unsigned i){unsigned r=hash32(i);return float(int((r&255)+((r>>8)&255)+((r>>16)&255))-383)/128.f;}
U raw[3*W*H],out[3*W*H];
struct Image{
 int w=0,h=0;
 vector<C> p;
 void init(int width,int height){w=width;h=height;p.resize(w*h);for(int i=0;i<w*h;i++)p[i]=C{float(raw[3*i]),float(raw[3*i+1]),float(raw[3*i+2]),0};}
 void load(string file){
  if(file=="-"){w=h=0;return;}
  if(file.substr(file.size()-3)=="jpg"){
   FILE*f=fopen(file.c_str(),"rb");if(!f){fprintf(stderr,"missing: %s\n",file.c_str());exit(2);}
   jpeg_decompress_struct j{};jpeg_error_mgr e;j.err=jpeg_std_error(&e);jpeg_create_decompress(&j);jpeg_stdio_src(&j,f);jpeg_read_header(&j,TRUE);
   j.out_color_space=JCS_RGB;jpeg_start_decompress(&j);if(uint64_t(j.output_width)*j.output_height>W*H)return (void)exit(13);
   while(j.output_scanline<j.output_height){U *q=raw+3*j.output_scanline*j.output_width;jpeg_read_scanlines(&j,&q,1);}
   init(j.output_width,j.output_height);jpeg_finish_decompress(&j);jpeg_destroy_decompress(&j);fclose(f);
  }else{
   png_image b{};b.version=PNG_IMAGE_VERSION;
   if(!png_image_begin_read_from_file(&b,file.c_str())){fprintf(stderr,"bad file %s\n",file.c_str());exit(2);}
   b.format=PNG_FORMAT_RGB;if(uint64_t(b.width)*b.height>W*H)return (void)exit(13);
   if(!png_image_finish_read(&b,NULL,raw,0,NULL))abort();init(b.width,b.height);png_image_free(&b);
  }
 }
 C get(float x,float y)const{
  x=clamp(x,0.f,w-1.001f);y=clamp(y,0.f,h-1.001f);int a=x,b=y;
  auto z=p.data()+a+b*w;
  return mix(mix(*z,z[1],x-a),mix(z[w],z[w+1],x-a),y-b);
 }
 C sample(float x,float y)const{return get(x*w/W,y*h/H);}
 void portion(int cell,int rows,int cols){
  if(!rows)return;
  int cw=w/cols,ch=h/rows,col=cell%cols,row=cell/cols;
  auto bound=[&](int center,bool v){
   int len=v?w:h,unit=v?cw:ch;if(center<1||center>=len-unit/2)return center;
   int best=center;float maxs=0;
   for(int i=center-unit/13;i<=center+unit/13;i++){
    float score=0;for(int u=0;u<(v?h:w);u+=4){
     int pos=v?(u*w+i):(i*w+u),step=v?1:w;
     score+=min(190.f,gap(p[pos],p[pos-step]));
    }
    score/=1.f+sq((i-center)*14.f/unit);
    if(score>maxs){best=i;maxs=score;}
   }
   return best;
  };
  int x0=bound(col*cw,true)+4,x1=bound((col+1)*cw,true)-4,y0=bound(row*ch,false)+4,y1=bound((row+1)*ch,false)-4;
  int n=x1-x0,m=y1-y0;
  vector<C>a(n*m);
  for(int y=0;y<m;y++)for(int x=0;x<n;x++){
   int i=(y+y0)*w+x+x0;C c=p[i],hf=c-.25f*(p[i-1]+p[i+1]+p[i-w]+p[i+w]);
   a[y*n+x]=c+.42f*hf;
  }
  w=n;h=m;p.swap(a);
 }
};
Image fg,bg,mask,inv1,inv2,clip;
float ridge[W],skyoff[W];
C sky[W];
float noise[256*256];
float mist(float x,float y){
 int a=floorf(x),b=floorf(y);x=ease(x-a);y=ease(y-b);int i=(b&255)<<8,j=((b+1)&255)<<8;a&=255;int c=(a+1)&255;
 return (1-y)*(noise[i+a]*(1-x)+noise[i+c]*x)+y*(noise[j+a]*(1-x)+noise[j+c]*x);
}
void findedge(int target){
 // Fit one shallow parabola to the strongest transition into textured foreground.
 float strength[180][76]{};
 for(int i=0;i<180;i++){
  float x=(i+.5f)*W/180;
  for(int n=0;n<76;n++){
   float y=310+7*n;
   C up=fg.sample(x,y-9),lo=fg.sample(x,y+9);
   strength[i][n]=min(170.f,gap(up,lo))+.34f*min(150.f,gap(up,fg.sample(x,y+21)));
  }
 }
 float high=-1,best=520,delta=128;
 for(int m=385;m<630;m+=4)for(int d=55;d<237;d+=6){
  float s=0;for(int i=0;i<180;i++){int q=clamp(int((m-310+d*sq((i-90)/90.f))/7),2,73);
   s+=strength[i][q]*2+strength[i][q-1]+strength[i][q+1]+.55f*(strength[i][q-2]+strength[i][q+2]);}
  s/=1+.20f*sq((m-523)/86.f)+.10f*sq((d-134)/91.f);if(s>high){high=s;best=m;delta=d;}
 }
 float off=clamp(best-target,-396.f,107.f);
 for(int i=0;i<W;i++){
  float q=sq((i-HW)/float(HW));
  ridge[i]=best+delta*q;skyoff[i]=off;
 }
}
#include "flight.h"
int main(int argc,char**argv){
 if(argc<3)return 2;
 for(int i=0;i<65536;i++)noise[i]=rnd(121*i+8);
 string root=argv[1];int quick=atoi(argv[2]);
 ifstream script(root+"/queue");float lift[502]{};
 for(int i=400;i<502;i++)script>>lift[i];
 inv1.load(root+"/type/38.png");inv2.load(root+"/type/39.png");
 for(int id=1;id<=38;id++){
  int start,end,cell,rows,cols,ty,fx,target;string path,photo;
  if(!(script>>start>>end>>path>>cell>>rows>>cols>>photo>>ty>>fx>>target)){fprintf(stderr,"queue %d\n",id);return 8;}
  int len=end-start;
  bool hero=(id==1||id==38),liveEnd=(id==38&&fx==9);
  mask.load(root+"/type/"+to_string(id==38?1:id)+".png");
  if(liveEnd){
   if(quick<0)return 0;
  }else{
   fg.load(path);bg.load(photo);
   if(fg.w){fg.portion(cell,rows,cols);findedge(target);}
   if(hero)for(int i=0;i<W;i++){
    C a{};for(int y=0;y<48;y+=3)for(int x=-90;x<=90;x+=5)a+=bg.sample(i+x,y);
    sky[i]=a/(16*37.f);
   }
  }
  C top{}; if(hero&&!liveEnd){for(auto c:sky)top+=c;top/=float(W);}
  bool motion=liveEnd||fx==10;
  for(int f=0;f<len;f++){
   int frame=f+start;
   if(motion){if(fread(raw,1,1280*720*3,stdin)!=1280*720*3)return 4;clip.init(1280,720);}
   if(quick==1 && (id==38 ? (frame!=418 && frame!=451 && frame!=501) : f!=len/2))continue;
   if(quick==2&&frame!=0&&frame!=401&&frame!=440&&frame!=480&&frame!=501)continue;
   float t=f/float(len-1),tm=hero&&!liveEnd?(id==1?f:f-101)*.04f:f*.04f;
   float zoom=hero?1.027f+.010f*tm:1.019f+(.014f+.024f*min(1.f,len/26.f))*t;
   float slide=hero?tm*6.f:(t-.5f)*(id%2?24:-25),rise=hero&&id==38&&!liveEnd?730-lift[frame]:0;
   int by=ty;
   Image const *letter=&mask;float track=1;
   if(id==38){
    if(liveEnd||frame<476){
     letter=frame<433?&inv1:&inv2;
     float pre=sq(1-sat((frame<433?frame-400:frame-433)/21.f));
     by=liveEnd?878:507-lift[frame]+int(pre*18);
     track=1+.063f*pre;
    }else{by=max(250,int(507-lift[frame]));track=1+.032*sq(sat((496-frame)/20.f));}
   }
   if(hero&&id!=38)by=231;
   float val=0,sum=0;int mid=by;
   for(int y=mid-50;y<=mid+50;y+=5)for(int x=570;x<1350;x+=11){
     C c=motion?clip.sample(x,y):bg.w?(y<rise?sky[x]:bg.sample(x,y-rise)):fg.sample(x,y+skyoff[x]);
     val+=luma(c);sum++;
   }
   bool ink=!liveEnd&&val/sum>134;
   if(hero&&!liveEnd){
    ink=(ty==250);
    dusk::step(tm);
   }
   C paper=ink?C{29,23,19,0}:C{255,248,233,0};
   auto scan=[&](int y){
    float qy=(y-rise-548)/zoom+548;
    float over=y-by+.5f*letter->h;
    for(int x=0;x<W;x++){
     float u=(x-HW+slide)/zoom+HW,v=qy;
     float xn=(x-HW)/float(HW),yn=(y-HH)/float(HH);
     C c{};
     if(motion)c=clip.sample(x,y);
     else if(bg.w){
      float bx=u,byy=v;
      if(hero)byy+=max(0,target-735)*.46f;
      if(fx==5){
       float core=ease((245-abs(u-797.f))/167.f)*ease((152-abs(v-520.f))/89.f);
       byy-=12.f*t*core;
      }
      if((fx==2||fx==5)&&byy>600){
       float amp=ease((byy-585)/265);
       float a=mist(bx*.011f+tm*1.8f,byy*.058f+tm*2.1f);
       byy+=amp*a*1.55f;bx+=amp*2.7f*mist(bx*.005f+tm,byy*.022f);
      }
      c=bg.sample(bx,byy);
      if(hero){
       float blend=ease((v+6)/96);
       float height=ease((-v+48)/479);
       C tint=C{18.f,11.f,-6.f,0};
       C horizon=mix(sky[x],top,.93f*height)+tint*sat(-v/570)-9.f*sq(xn)*height;
       c=mix(horizon,c,blend);
       if((fx==2||fx==6||fx==7)&&x<608&&v<360&&v>52){
        float a=dusk::flight(u,v);
        c=mix(c,C{31,27,28,0},a);
       }
      }
      if((fx==2||fx==5)&&byy>630)c*=1+.10f*ease((byy-590)/191)*ease((luma(c)-91)/135)*mist(u*.014f+tm*2,byy*.069f-tm*3);
     }
     if(!motion&&fg.w){
      float a=(u-960)*(hero?1.006f:1)+960,b=v+skyoff[x];
      if(fx==1&&v>346){
       float A=ease((v-346)/167.f);a+=5.6f*A*mist(.0035f*u-tm*1.1f,.003f*v+tm*.67f);
       b+=2.65f*A*mist(.006f*u-tm,.003f*v+tm);
      }
      float r=ridge[clamp(int(a),0,W-1)];
      if(!bg.w&&b>r&&skyoff[x]>0)b-=skyoff[x]*sat((b-r)/(1080+skyoff[x]-r));
      if(!bg.w&&b<r&&skyoff[x]<0)b-=skyoff[x]*sat((r-b)/(r-skyoff[x]));
      C mat=fg.sample(a,b);
      if(bg.w){
       float weight=ease((b-r-6)*.12f);
       c=mix(c,mat,weight);
      }else c=mat;
      if(fx==3&&v<650&&v>35){
       float z=(633-v)/530.f;
       float a1=mist(u*.006f+.6f*mist(u*.004f,v*.004f+tm),v*.0034f+tm*1.03f);
       float a2=mist(u*.019f-.33f*a1,v*.0067f+tm*1.78f);
       c+=C{46,45,43,0}*(ease(z*4)*ease(1-z)*ease(1-fabsf(xn))*max(0.f,.37f+a1*.57f+a2*.27f));
      }
     }
     float Y=luma(c);
     float shimmer=ease((Y-123)/101)*ease((v-380)/213)/(1+17*sq(xn-.58f*sinf(tm*2.1f-.83f)));
     c=(Y+(c-Y)*(bg.w?1.065f:1.018f)-119)*1.024f+120;
     c*=1-.023f*(xn*xn+yn*yn)+.096f*shimmer;
     if(bg.w||liveEnd||rows==3||rows==0||motion){
      float shadow=ease(1-abs(xn)*1.27f)*ease(1-abs(y-by)/(hero?350.f:227.f));
      if(ink)c=mix(c,C{246,233,211,0},shadow*(hero?.28f:.19f));
      else c*=1-shadow*(liveEnd?.61f:(hero?.56f:.44f));
     }
     if(over>0&&over<letter->h&&abs(x-HW)<470){
      float ix=(x-960)/track+450;
      float alpha=sat(letter->get(ix,over)[0]/(hero?213.f:225.f));
      if(bg.w||liveEnd||rows==3||rows==0||motion){
       float sh=(.50f*letter->get(ix-2,over-3)[0]+.5f*letter->get(ix+2,over-3)[0])/255.f;
       c=mix(c,ink?C{255,247,221,0}:C{0,0,0,0},sh*.62f);
      }
      c=mix(c,paper,alpha);
     }
     int pos=y*W+x;
     float grain=1.76f*rnd(unsigned(pos)+unsigned(frame%501)*3319051U);
     for(int b=0;b<3;b++)out[3*pos+b]=clamp(c[b]+grain+.5f,0.f,255.f);
    }
   };
#ifdef __APPLE__
   dispatch_apply(H,dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^(size_t y){scan(int(y));});
#else
   #pragma omp parallel for
   for(int y=0;y<H;y++)scan(y);
#endif
   if(fwrite(out,1,sizeof(out),stdout)!=sizeof(out))return 1;
  }
 }
}
