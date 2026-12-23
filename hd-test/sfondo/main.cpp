#include "hd_world.h"
#include <fstream>
#include <string>
#include <cstdlib>
#include <cmath>
int H[65][65];bool cutb[64][64];
u16 mem_read16(u32 a){ if(a<0x100000){int i=(a-0x1000)/8;return (u16)(s16)H[i/65][i%65];} int i=(a-0x100000)/16;return cutb[i/64][i%64]?2:0;}
int main(){std::ifstream f(std::string(getenv("TB_HD"))+"/ground.txt");std::string w;int v;f>>w>>v;for(auto&r:H)for(int&h:r)f>>h;
 for(int z=0;z<64;z++)for(int x=0;x<64;x++)cutb[z][x]=abs(H[z][x]-H[z+1][x+1])>abs(H[z][x+1]-H[z+1][x]);
 if(!hd_ground_ready(0x100000,0x1000))return 1;
 auto h=[&](int x,int z){return H[z][x]/8.f;};
 FILE*o=fopen("tris.bin","wb");long n=0;
 for(int z=0;z<64;z++)for(int x=0;x<64;x++){int t=z*64+x;if(!hd_ground_has(t))continue;
  for(int k=0;k<2;k++){int out=cutb[z][x]?(k?0:3):(k?1:2);int c[3],m=0;for(int i=0;i<4;i++)if(i!=out)c[m++]=i;
   const HdPiece&p=hd_ground_piece(t,c[0],c[1],c[2]);int s=0;
   for(auto&sh:p.shapes){s++;for(int i=1;i+1<sh.n;i++)for(int q:{0,i,i+1}){auto&P=p.pts[sh.first+q];
     float a=P.x,b=P.z,H00=h(x,z),H10=h(x+1,z),H01=h(x,z+1),H11=h(x+1,z+1),y;
     if(cutb[z][x]) y=out==3?H00+(H10-H00)*a+(H01-H00)*b:H11+(H01-H11)*(1-a)+(H10-H11)*(1-b);
     else y=out==1?H00+(H11-H01)*a+(H01-H00)*b:H00+(H10-H00)*a+(H11-H10)*b;
     float v[6]={x+a,y+s*0.00012f,z+b,P.r/255.f,P.g/255.f,P.b/255.f};fwrite(v,4,6,o);n++;}}}}
 fprintf(stderr,"%ld verts\n",n);fclose(o);}
