namespace dusk {
struct Wing {
 float cx,cy,size,az,flap,bend,shade;
};
Wing gulls[4];
void step(float tm){
 for(int i=0;i<4;i++){
  float tau=tm+4.04f;
  float span[4]={20.4f,15.1f,18.1f,15.4f};
  float dx[4]={52,146,216,79};float dy[4]={243,207,248,164};
  float v[4]={79,74,77,73};
  float phase=tm*(11.6f+.8f*i)+i*2.3f+.33f*sin(2.2f*tm+float(i));
  float glide=.15f+.85f*ease((.72f+sin(tm*2.5f+i*4.95f))/.86f);
  float elbow=.24f+glide*.58f*sin(phase);
  float tip=.02f+glide*.82f*sin(phase-.63f);
  gulls[i]={dx[i]+tau*v[i]+3.f*sin(tm*1.95f+i),dy[i]-tau*(5+i)+6.5f*sinf(tm*1.68f+i)+1.75f*glide*sin(phase-.9f),span[i],.125f*sinf(tm*2.9f+i)-.15f,elbow,tip,i==0?.72f:(i==2?.65f:.54f)};
 }
}
float flight(float u,float v){
 float a=0;
 for(auto& q:gulls){
   float dx=u-q.cx,dy=v-q.cy;
   if(fabsf(dx)>q.size*1.14f||fabsf(dy)>q.size*1.08f)continue;
   float x=dx/q.size,y=dy/q.size;
   y-=q.az*x;
   float side=x<0?-1.f:1.f;
   float w=abs(x)*(.98f+.12f*fabsf(q.bend)+side*.08f);
   float r=sat(w*1.91f),k=sat((w-.50f)*2);
   float feather=.125f*r+.17f*sinf(w*3.4f)+q.flap*.48f*r+q.bend*k*.43f-.155f*k*k;
   float width=.027f+.061f*sin(3.14159f*(.19f+.81f*w))+.016f*sq(1-r);
   float cover=ease(.47f+(width-fabsf(y+feather))*q.size*.58f)*(1-ease((w-.8f)/.21f));
   float body=ease((1.f-sq((x-.047f)/.255f)-sq((y+.035f*x)/.085f))*1.08f+.22f);
   float beak=ease((1.f-sq((x-.242f)/.175f)-sq((y+.027f)/.034f))*.6f);
   a=max(a,max(max(body,beak*.81f),cover)*q.shade);
 }
 return a;
}
}
