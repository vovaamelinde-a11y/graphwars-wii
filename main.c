#include <gccore.h>
#include <wiiuse/wpad.h>
#include <network.h>
#include <fat.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <errno.h>
static u32 *fb; static int W2; static char ip[64]="127.0.0.1", buf[65536];
static void dot(int x,int y,u32 c){ if(x>=0&&x<640&&y>=0&&y<480) fb[y*W2+x/2]=c; }
static void disc(int cx,int cy,int r,u32 c){ for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++) if(x*x+y*y<=r*r) dot(70+cx+x,20+cy+y,c); }
static int get(const char *path){
  struct sockaddr_in a; memset(&a,0,sizeof a);
  a.sin_family=AF_INET; a.sin_port=htons(8080); a.sin_addr.s_addr=inet_addr(ip);
  int s=net_socket(AF_INET,SOCK_STREAM,IPPROTO_IP); if(s<0) return 0;
  if(net_connect(s,(struct sockaddr*)&a,sizeof a)<0){net_close(s);return 0;}
  char rq[600]; int n=snprintf(rq,sizeof rq,"GET %s HTTP/1.0\r\n\r\n",path); net_write(s,rq,n);
  int len=0; while((n=net_read(s,buf+len,sizeof(buf)-1-len))>0) len+=n;
  net_close(s); buf[len]=0;
  char *b=strstr(buf,"\r\n\r\n"); if(!b) return 0;
  memmove(buf,b+4,strlen(b+4)+1); return 1;
}
static void draw(char *msg){
  for(int y=20;y<=320;y++)for(int x=70;x<=570;x+=2) dot(x,y,COLOR_WHITE);
  for(char *l=strtok(buf,"\n");l;l=strtok(NULL,"\n")){
    int a,b,c,d,e; char nm[16];
    if(l[0]=='M') snprintf(msg,80,"%s",l+12);
    else if(l[0]=='O'&&sscanf(l+2,"%d %d %d",&a,&b,&c)==3) disc(a,b,c,COLOR_BLACK);
    else if(l[0]=='L'&&sscanf(l+2,"%d %d",&a,&b)==2) disc(a,b,2,COLOR_GREEN);
    else if(l[0]=='P'&&sscanf(l+2,"%d %d %d %d %d %15s",&a,&b,&c,&d,&e,nm)==6){
      if(e) disc(a,b,11,COLOR_YELLOW);
      disc(a,b,7,!d?COLOR_GRAY:c?COLOR_BLUE:COLOR_RED);
    }
  }
}
int main(void){
  VIDEO_Init(); WPAD_Init();
  GXRModeObj *m=VIDEO_GetPreferredMode(NULL);
  fb=MEM_K0_TO_K1(SYS_AllocateFramebuffer(m)); W2=m->fbWidth/2;
  VIDEO_Configure(m); VIDEO_ClearFrameBuffer(m,fb,COLOR_BLACK);
  VIDEO_SetNextFramebuffer(fb); VIDEO_SetBlack(FALSE); VIDEO_Flush(); VIDEO_WaitVSync();
  CON_Init(fb,20,340,600,120,m->fbWidth*VI_DISPLAY_PIX_SZ);
  printf("=== GRAPHWARS WII ===\n");
  for(int i=0;i<600;i++){ int y=170+(int)(sin(i/30.0)*90); for(int k=0;k<4;k++) dot(20+i,y+k,COLOR_GREEN); if(i%5==0) VIDEO_WaitVSync(); }
  if(fatInitDefault()){ FILE *f=fopen("sd:/apps/graphwarswii/server.txt","r"); if(f){ fscanf(f,"%63s",ip); fclose(f);} }
  while(net_init()==-EAGAIN) VIDEO_WaitVSync();
  char cfg[16],nmask[16],gw[16]; if_config(cfg,nmask,gw,true,20);
  int id=0, sel=0, frame=0, len[80], n=0; char expr[100]="", msg[80]="Connecting...";
  const char *t[]={"x","1","2","3","4","5","6","7","8","9","0",".","+","-","*","/","^","(",")","sin(","cos(","abs(","sqrt("};
  const int T=sizeof(t)/sizeof(*t);
  while(1){
    WPAD_ScanPads(); u32 k=WPAD_ButtonsDown(0); int redraw=k!=0;
    if(k&WPAD_BUTTON_HOME) break;
    if(k&WPAD_BUTTON_RIGHT) sel=(sel+1)%T;
    if(k&WPAD_BUTTON_LEFT) sel=(sel+T-1)%T;
    if((k&WPAD_BUTTON_A)&&n<80&&strlen(expr)+strlen(t[sel])<=80){ len[n++]=strlen(t[sel]); strcat(expr,t[sel]); }
    if((k&WPAD_BUTTON_B)&&n) expr[strlen(expr)-len[--n]]=0;
    if((k&WPAD_BUTTON_PLUS)&&id){
      char p[400]; int o=sprintf(p,"/fire?i=%d&f=",id);
      for(char *c=expr;*c;c++) o+=sprintf(p+o,"%%%02X",(unsigned char)*c);
      get(p); frame=0;
    }
    if(frame++%60==0){
      redraw=1;
      if(!id){ if(get("/join?n=Wii")) id=atoi(buf); else snprintf(msg,80,"No server at %s",ip); }
      else { char p[40]; sprintf(p,"/state?i=%d",id); if(get(p)){ if(buf[0]=='X') id=0; else draw(msg);} else strcpy(msg,"Connection lost"); }
    }
    if(redraw) printf("\x1b[2J%s\ny = %s\nSymbol: < %s >\nA add, B delete, + FIRE, HOME exit",msg,expr,t[sel]);
    VIDEO_WaitVSync();
  }
  return 0;
}
