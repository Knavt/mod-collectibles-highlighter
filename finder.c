#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <wchar.h>
typedef uint64_t U;
typedef unsigned I;
static wchar_t path[MAX_PATH];
static HMODULE mod;
#define API __declspec(dllimport)
API void nativeInit(U); API void nativePush64(U); API U *nativeCall(void); API BOOL nativeExists(U);
API void drawText(const char*,float,float,float,I,int); API void drawRect(float,float,float,float,I);
API void blockGameInput(I); API void scriptWait(DWORD); API void scriptRegister(HMODULE,void(*)(void)); API void scriptUnregister(HMODULE);
typedef void (*Key)(DWORD,WORD,BYTE,BOOL,BOOL,BOOL,BOOL);
API void keyboardHandlerRegister(Key); API void keyboardHandlerUnregister(Key);
#define PED 0x6471F11FF69D8A77ULL
#define POS 0x6C660BB25792A0F9ULL
#define ADD 0x09692FFDAAB262ACULL
#define DEL 0xB8555AB50D3C3625ULL
#define HAS 0xBF7F4C4E327D05E8ULL
#define CAM 0x13D4BE90ACAD1FDAULL
#define BLIPPOS 0x684259FCDFE3CE68ULL
#define OFFSET 0x4F1ED7B7E7660CD7ULL
typedef struct {float x,y,z,w;} Vec;
typedef struct {float x,y; I id; int group; const char *type; int icon;} Point;
static const struct {I hash;const char*slug;} symbols[]={
#include "symbols.inc"
};
static const Point pts[]={
#include "points.inc"
};
static const char *groups[]={"Карточки","Коллекции и журналы","Морские находки","Пасхалки и искусство","Сканирование WAiNK","Тайники и ящики","Ограбления и сейфы","Встречи и задания","Трюки","Снаряжение","Спорт и досуг","Транспорт","Места и службы","Магазины и еда"};
enum {N=sizeof pts/sizeof *pts,G=sizeof groups/sizeof *groups};
static const int ranges[]={25,50,75,100,150,250};
static struct Prefs {I version,enabled,notify,pin,radius,mask,n,hidden[N];} opt={3,1,1,0,2,63,0,{0}};
static Vec player;
static BYTE hidden[N];
static I autoCards;
static const struct {I id;float z;} elevations[]={
#include "heights.inc"
};
static float altitude[N];
static int totals[G],found[G];
static void initStats(void){
 for(int i=0;i<N;i++){
  int g=pts[i].group;totals[g]++;found[g]+=hidden[i];
  for(size_t j=0;j<sizeof elevations/sizeof *elevations;j++)
   if(elevations[j].id==pts[i].id){altitude[i]=elevations[j].z;break;}
 }
}
static const char*level(int i){
 if(!altitude[i])return "";
 float dz=altitude[i]-player.z;
 return dz>=3?"выше":dz<=-3?"ниже":"";
}
static int target=-1,page,row,menu,dirty=1,failed,pinOK,valid;
static float dist;

static int usable(Vec v){
 return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z)&&fabsf(v.x)<16000&&fabsf(v.y)<16000&&fabsf(v.z)<4000&&(v.x!=0||v.y!=0);
}
static float sq(float x){return x*x;}
static float delta(Vec a,Vec b){return sq(a.x-b.x)+sq(a.y-b.y);}
enum {LIMIT=32, HOT=10};
static int list[N],count,selected=-1,radar,requestMap,actual;
static float meters[N],sample[N];
static int trend[N];
static ULONGLONG expiry[N],sampleTime[N],stamp[N],frame,feedbackEnd;
static const char*feedback="";
static void note(const char*t){feedback=t;feedbackEnd=GetTickCount64()+2200;}
static int byRange(const void*a,const void*b){
 int i=*(const int*)a,j=*(const int*)b;
 return meters[i]==meters[j]?i-j:meters[i]<meters[j]?-1:1;
}
static int slot(int i){for(int j=0;j<count;j++)if(list[j]==i)return j;return -1;}
static int nearest(Vec v){
 count=0;frame++;
 if(!opt.enabled||!usable(v)){selected=-1;return -1;}
 ULONGLONG now=GetTickCount64();
 for(int i=0;i<N;i++){
  const Point *p=pts+i;
  if(hidden[i]||!(opt.mask&(1u<<p->group)))continue;
  float q=sq(v.x-p->x)+sq(v.y-p->y);
  if(q>sq(ranges[opt.radius]))continue;
  float d=sqrtf(q);
  if(!stamp[i]||stamp[i]+1!=frame){
   expiry[i]=now+4600;trend[i]=0;sample[i]=d;sampleTime[i]=now;
  }else{
   if(meters[i]<=HOT&&d>HOT)expiry[i]=now+1600;
   if(now-sampleTime[i]>=600){
    float diff=sample[i]-d;
    trend[i]=diff>.18f?1:diff<-.18f?-1:0;
    sample[i]=d;sampleTime[i]=now;
   }
  }
  stamp[i]=frame;meters[i]=d;list[count++]=i;
 }
 qsort(list,count,sizeof(int),byRange);
 if(slot(selected)<0)selected=count?list[0]:-1;
 dist=count?meters[list[0]]:0;
 return count?list[0]:-1;
}
static const char *modes[]={"Выкл","Ближайшая","Авто 15 м","Все рядом"};
static void hidePoint(int i){
 if(i<0||hidden[i]||opt.n>=N||dirty)return;
 hidden[i]=1;found[pts[i].group]++;opt.hidden[opt.n++]=pts[i].id;selected=-1;note("Найдено");
}
static void undo(void){
 if(!opt.n)return;
 --opt.n;for(int i=0;i<N;i++)if(pts[i].id==opt.hidden[opt.n]){hidden[i]=0;found[pts[i].group]--;selected=i;break;}
 note("Отметка снята");
}
static void save(void){
 FILE*f=_wfopen(path,L"wb");failed=!f;
 if(f){failed=fwrite(&opt,sizeof opt,1,f)!=1||fwrite(&autoCards,sizeof autoCards,1,f)!=1;failed|=fclose(f)!=0;}
}
static void load(void){
 DWORD n=GetModuleFileNameW(mod,path,MAX_PATH);
 if(!n||n>MAX_PATH-9){path[0]=0;return;}
 wcscat(path,L".nearby");
 FILE*f=_wfopen(path,L"rb");if(!f)return;
 static struct Prefs t;
 if(fread(&t,sizeof t,1,f)==1&&(t.version==2||t.version==3)&&t.n<=N&&t.radius<6&&t.pin<4){
  if(t.version==2){t.version=3;t.pin=0;}opt=t;
  if(fread(&autoCards,sizeof autoCards,1,f)!=1||autoCards>1)autoCards=0;
  for(I j=0;j<t.n;j++)for(int i=0;i<N;i++)if(pts[i].id==t.hidden[j]){hidden[i]=1;break;}
 }
 fclose(f);
}
static void key(DWORD k,WORD repeat,BYTE code,BOOL ext,BOOL alt,BOOL held,BOOL up){
 if(up||held||alt)return;
 if(k==VK_F5){radar=0;menu=!menu;page=row=0;return;}
 if(k==VK_F6){menu=0;radar=!radar;selected=target;requestMap=0;dirty=1;return;}
 if(k==VK_F7){opt.pin=(opt.pin+1)%4;note(modes[opt.pin]);dirty=1;save();return;}
 if(radar){
  if(k==VK_NUMPAD9||k==VK_GAMEPAD_Y){requestMap=1;dirty=1;return;}
  if(k==VK_NUMPAD0||k==VK_GAMEPAD_B){radar=0;return;}
  if(k==VK_NUMPAD8||k==VK_GAMEPAD_DPAD_UP||k==VK_NUMPAD2||k==VK_GAMEPAD_DPAD_DOWN){
   if(count)selected=list[(slot(selected)+count+((k==VK_NUMPAD8||k==VK_GAMEPAD_DPAD_UP)?-1:1))%count];
   return;
  }
  if(k==VK_NUMPAD5||k==VK_GAMEPAD_A)hidePoint(selected);
  else if(k==VK_NUMPAD7||k==VK_GAMEPAD_X)undo();
  else if(k==VK_NUMPAD4||k==VK_GAMEPAD_DPAD_LEFT)opt.pin=(opt.pin+3)%4;
  else if(k==VK_NUMPAD6||k==VK_GAMEPAD_DPAD_RIGHT)opt.pin=(opt.pin+1)%4;
  else return;
  dirty=1;save();return;
 }
 if(!menu)return;
 int rows=page?G+1:8;
 switch(k){
 case VK_NUMPAD0:case VK_GAMEPAD_B:if(page){page=0;row=4;}else menu=0;return;
 case VK_NUMPAD8:case VK_GAMEPAD_DPAD_UP:row=(row+rows-1)%rows;return;
 case VK_NUMPAD2:case VK_GAMEPAD_DPAD_DOWN:row=(row+1)%rows;return;
 case VK_NUMPAD4:case VK_GAMEPAD_DPAD_LEFT:case VK_NUMPAD6:case VK_GAMEPAD_DPAD_RIGHT:
 case VK_NUMPAD5:case VK_GAMEPAD_A:break;
 default:return;}
 int ok=k==VK_NUMPAD5||k==VK_GAMEPAD_A;
 int left=k==VK_NUMPAD4||k==VK_GAMEPAD_DPAD_LEFT;
 if(page){
  if(row)opt.mask^=1u<<(row-1);
  else opt.mask=(opt.mask==((1u<<G)-1))?0:((1u<<G)-1);
 }else switch(row){
 case 0:opt.enabled^=1;break;
 case 1:opt.radius=(opt.radius+(left?5:1))%6;break;
 case 2:opt.notify^=1;break;
 case 3:opt.pin=(opt.pin+(left?3:1))%4;break;
 case 4:if(ok||!left){page=1;row=0;}return;
 case 5:if(ok){menu=0;radar=1;selected=target;requestMap=0;dirty=1;}return;
 case 6:if(ok)undo();break;
 case 7:autoCards^=1;break;
 }
 dirty=1;save();
}
static Vec readvec(void){Vec v={0};U*r=nativeCall();if(r)memcpy(&v,r,sizeof v);return v;}
// ViceHook 0.6.1 sdk/inc/types.h: Entity occupies two full VM cells.
// Copy both before starting another call, as the return buffer is reused.
typedef struct {U a,b;} EntityRef;
static const char *status="Загрузка позиции";
static void pushEntity(EntityRef e){
 nativePush64(e.a);nativePush64(e.b);
}
// One row per GTABase card series, indexed by symbols.inc, item IDs from ragetools/vi-data.
static const I series[][36]={
#include "cards.inc"
};
_Static_assert(sizeof series/sizeof *series==18,"card sets");
#define INV 0x5C09919CEC2DCB5DULL
#define QTY 0x0368842118780FA2ULL
static EntityRef current;
static int autoReady;
static void checkPickup(ULONGLONG now){
 static EntityRef owner;
 static int watched=-1,lastCount,inventory;
 static ULONGLONG lastPoll;
 if(!autoReady||!autoCards||!valid||!opt.enabled||dirty||!count){
  watched=-1;return;
 }
 if(now-lastPoll<400)return;
 int i=-1;
 for(int k=0;k<count&&meters[list[k]]<=12;k++){
  int j=list[k];
  if(pts[j].group||pts[j].icon<101||pts[j].icon>=119)continue;
  if(altitude[j]&&fabsf(altitude[j]-player.z)>4)continue;
  if(i>=0){watched=-1;return;}
  i=j;
 }
 if(i<0){watched=-1;return;}
 nativeInit(INV);pushEntity(current);int inv=(int)nativeCall()[0];
 if(inv<=0){watched=-1;return;}
 int total=0;
 const I*items=series[pts[i].icon-101];
 for(int j=0;j<36&&items[j];j++){
  nativeInit(QTY);nativePush64((I)inv);nativePush64(items[j]);nativePush64(1);
  int q=(int)nativeCall()[0];if(q<0||q>999){watched=-1;return;}total+=q;
 }
 int got=watched==i&&owner.a==current.a&&owner.b==current.b&&inventory==inv&&
         now-lastPoll<=1300&&meters[i]<=6&&total==lastCount+1;
 lastPoll=now;lastCount=total;inventory=inv;owner=current;watched=i;
 if(got&&opt.n<N){hidePoint(i);note("Карточка найдена • F6 / 7 отмена");save();watched=-1;nearest(player);}
}
static int position(void){
 player=(Vec){0};
 if(!nativeExists(PED)){status="Нет PLAYER_PED_ID";return 0;}
 nativeInit(PED);U *r=nativeCall();
 if(!r||!(r[0]|r[1])){status="Персонаж ещё не загружен";return 0;}
 EntityRef ped={r[0],r[1]};current=ped;
 if(nativeExists(POS)){
  nativeInit(POS);pushEntity(ped);nativePush64(0);player=readvec();
 }
 if(!usable(player)&&nativeExists(OFFSET)){
  // The entity's local origin transformed to world space.
  nativeInit(OFFSET);pushEntity(ped);nativePush64(0);nativePush64(0);
  player=readvec();
 }
 if(!usable(player)){status="Нет позиции персонажа";return 0;}
 if(nativeExists(CAM)){
  nativeInit(CAM);Vec cam=readvec();
  if(usable(cam)&&delta(cam,player)>sq(120)){
   status="Камера далеко от персонажа";return 0;
  }
 }
 return 1;
}
#define SPRITE 0xF812ADA38B08B2CDULL
#define WAYACTIVE 0x3954A11BDFD4E440ULL
#define WAYPOS 0x3C0878C4D64CF2F8ULL
static void selectGPS(void){
 if(!nativeExists(WAYACTIVE)||!nativeExists(WAYPOS))return;
 nativeInit(WAYACTIVE);if(!(nativeCall()[0]&255))return;
 nativeInit(WAYPOS);Vec w=readvec();if(!usable(w))return;
 float best=sq(8);int pick=-1;
 for(int j=0;j<count;j++){
  int i=list[j];float d=sq(w.x-pts[i].x)+sq(w.y-pts[i].y);
  if(d<best){best=d;pick=i;}
 }
 if(pick>=0){selected=pick;note("Выбрано по GPS");}
 else note("GPS далеко • выбери точку");
}
typedef struct {int id,h;} Pin;
static Pin pins[LIMIT];
static int owned(Pin b){
 if(!b.h)return 0;
 nativeInit(HAS);nativePush64((I)b.h);if(!(nativeCall()[0]&255))return 0;
 nativeInit(BLIPPOS);nativePush64((I)b.h);Vec v=readvec();
 return usable(v)&&sq(v.x-pts[b.id].x)+sq(v.y-pts[b.id].y)<9;
}
static void drop(int h){
 _Alignas(16) U cell[2]={(I)h,0};
 nativeInit(DEL);nativePush64((U)cell);nativeCall();
}
static int wanted(void){
 if(!opt.pin||!count)return 0;
 if(opt.pin==1)return 1;
 int n=0;while(n<count&&n<LIMIT&&(opt.pin==3||meters[list[n]]<=15))n++;
 return n;
}
static void mark(void){
 if(!pinOK)return;
 int n=wanted();Pin next[LIMIT]={0};
 for(int j=0;j<actual;j++){
  Pin b=pins[j];if(!owned(b))continue;
  int k=slot(b.id);
  if(k>=0&&k<n)next[k]=b;else drop(b.h);
 }
 int made=0;
 for(int j=0;j<n&&made<4;j++)if(!next[j].h){
  int i=list[j];const Point*p=pts+i;
  Vec v={p->x,p->y,altitude[i]?altitude[i]:player.z,0};U a[2];memcpy(a,&v,16);
  nativeInit(ADD);nativePush64(0x1857a152);nativePush64(a[0]);nativePush64(a[1]);
  int h=nativeCall()[0];if(!h)break;
  Pin b={i,h};if(!owned(b)){drop(h);break;}
  if(nativeExists(SPRITE)){
   nativeInit(SPRITE);nativePush64((I)h);nativePush64(symbols[p->icon].hash);nativePush64(0);nativeCall();
  }
  next[j]=b;made++;
 }
 actual=0;for(int j=0;j<n;j++)if(next[j].h)pins[actual++]=next[j];
}
static const char*bearing(int i){
 if(meters[i]<1.5f)return "здесь";
 static const char *dirs[]={"С","СВ","В","ЮВ","Ю","ЮЗ","З","СЗ"};
 return dirs[((int)roundf(atan2f(pts[i].x-player.x,pts[i].y-player.y)*1.273239545f)+8)%8];
}
#define BG 0x101827ff
#define MINT 0x61E5C1ff
#define WHITE 0xF5F8FCff
#define MUTED 0xA6B7CDff
API int createTexture(const char*);
API void drawImage(int,float,float,float,float,float);
#include "icons.inc"
enum {TYPES=sizeof symbols/sizeof *symbols};
_Static_assert(sizeof images/sizeof *images==TYPES+G,"icon count");
static int textures[TYPES+G];
static void loadIcons(void){
 wchar_t dir[MAX_PATH];DWORD n=GetTempPathW(MAX_PATH,dir);
 for(int i=0;i<TYPES+G;i++)textures[i]=-1;
 if(!n||n>MAX_PATH-44)return;
 wcscat(dir,L"LeonidaFinder-110");
 if(!CreateDirectoryW(dir,NULL)&&GetLastError()!=ERROR_ALREADY_EXISTS)return;
 if(GetFileAttributesW(dir)&FILE_ATTRIBUTE_REPARSE_POINT)return;
 for(int i=0;i<TYPES+G;i++){
  wchar_t file[MAX_PATH];char name[MAX_PATH*4];
  swprintf(file,MAX_PATH,L"%ls\\%03d.png",dir,i);
  const unsigned char*p=(const unsigned char*)images[i];DWORD len=p[0]+256*p[1],written=0;
  HANDLE f=CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
  if(f!=INVALID_HANDLE_VALUE){
   BOOL ok=WriteFile(f,p+2,len,&written,NULL);CloseHandle(f);
   if(!ok||written!=len){DeleteFileW(file);continue;}
  }else if(GetLastError()!=ERROR_FILE_EXISTS)continue;
  if(WideCharToMultiByte(CP_UTF8,0,file,-1,name,sizeof name,NULL,NULL))textures[i]=createTexture(name);
 }
}
static void icon(int i,float x,float y,float h){
 if(textures[i]>=0)drawImage(textures[i],x-h*.28125f,y-h*.5f,h*.5625f,h,1);
 else drawRect(x-.003f,y-.005f,.006f,.01f,MINT);
}
static const char*heat(int i){
 return meters[i]<=1.5f?"Здесь":trend[i]>0?"Теплее":trend[i]<0?"Холоднее":meters[i]<=10?"Рядом":"";
}
static void notices(ULONGLONG now){
 int rows=0,more=0;
 for(int j=0;opt.notify&&j<count;j++){
  int i=list[j];if(meters[i]>HOT&&now>=expiry[i])continue;
  if(rows>=7){more++;continue;}
  float y=.105f+rows*.082f;rows++;
  char s[170];I c=meters[i]>HOT?MINT:trend[i]<0?0x87CAFFFF:0xFFBD6AFF;
  drawRect(.675f,y,.302f,.076f,BG);drawRect(.675f,y,.002f,.076f,c);
  icon(pts[i].icon,.698f,y+.038f,.049f);
  snprintf(s,sizeof s,"Рядом есть %s",pts[i].type);
  drawText(s,.721f,y+.009f,.017f,WHITE,0);
  snprintf(s,sizeof s,"%.1f м   %s   %s   %s",meters[i],bearing(i),level(i),heat(i));
  drawText(s,.721f,y+.04f,.017f,c,0);
  drawText("F6",.965f,y+.041f,.014f,MUTED,2);
 }
 if(more){char s[48];snprintf(s,sizeof s,"Ещё %d   /   F6",more);drawText(s,.964f,.105f+rows*.082f,.018f,WHITE,2);}
}
static void localMap(void){
 blockGameInput(3);char s[160];
 drawRect(.117f,.12f,.766f,.76f,BG);
 drawText("Карта рядом",.14f,.145f,.028f,WHITE,0);
 snprintf(s,sizeof s,"%d м    /    %d точек",ranges[opt.radius],count);
 drawText(s,.478f,.151f,.018f,MINT,2);
 const float x=.31f,y=.499f,r=.273f;
 drawRect(.14f,.2f,.34f,.598f,0x18283aff);
 for(int j=-4;j<=4;j++){
  drawRect(x+r*j*.140625f,.207f,.0009f,.582f,0x273b4fff);
  drawRect(.146f,y+r*j*.25f,.328f,.0015f,0x273b4fff);
 }
 drawText("С",x,.203f,.017f,MUTED,1);
 drawRect(x-.005f,y-.009f,.01f,.018f,MINT);
 drawText("Вы",x,y+.01f,.015f,MINT,1);
 int pick=slot(selected);
 for(int j=count-1;j>=-1;j--){
  int i=j<0?selected:list[j];if(i<0||(j>=0&&i==selected))continue;
  float u=x+(pts[i].x-player.x)*r*.5625f/ranges[opt.radius];
  float v=y-(pts[i].y-player.y)*r/ranges[opt.radius];
  if(j<0)drawRect(u-.014f,v-.025f,.028f,.05f,MINT);
  icon(pts[i].icon,u,v,j<0?.045f:.031f);
 }
 drawText("Метки на мини-карте",.504f,.15f,.018f,MUTED,0);
 drawText(pinOK?modes[opt.pin]:"Недоступны",.86f,.15f,.018f,MINT,2);
 int start=pick-3;if(start>count-8)start=count-8;if(start<0)start=0;
 if(!count)drawText(!valid?status:!opt.enabled?"Поиск выключен":"Нет точек в радиусе",.51f,.24f,.019f,WHITE,0);
 for(int j=start;j<count&&j<start+8;j++){
  int i=list[j];float top=.20f+(j-start)*.062f;
  if(i==selected)drawRect(.499f,top,.36f,.058f,0x22414Dff);
  icon(pts[i].icon,.518f,top+.029f,.04f);
  drawText(pts[i].type,.538f,top+.006f,.017f,WHITE,0);
  snprintf(s,sizeof s,"X %.0f   Y %.0f   %s",pts[i].x,pts[i].y,level(i));
  drawText(s,.538f,top+.031f,.013f,MUTED,0);
  snprintf(s,sizeof s,"%.1f м   %s",meters[i],bearing(i));
  drawText(s,.85f,top+.016f,.017f,MINT,2);
 }
 drawText("5   Найдено",.507f,.713f,.021f,selected>=0?MINT:MUTED,0);
 drawText("7   Отменить",.85f,.713f,.017f,opt.n?WHITE:MUTED,2);
 snprintf(s,sizeof s,"На мини-карте %d    /    Скрыто %u",actual,opt.n);
 drawText(s,.508f,.761f,.016f,MUTED,0);
 drawText("8 / 2   Выбор       4 / 6   Метки       9   По GPS       F5   Меню       0   Закрыть",.5f,.824f,.018f,WHITE,1);
}
static const char*onoff(int b){return b?"Вкл":"Выкл";}
static void panel(void){
 blockGameInput(3);
 char s[160],value[48];int n=page?G+1:8;
 float x=.045f,y=.089f,w=page?.395f:.32f,h=.236f+n*.035f;
 drawRect(x,y,w,h,BG);drawRect(x,y,w,.004f,MINT);
 drawText(page?"Фильтры":"Рядом",x+.014f,y+.014f,.029f,WHITE,0);
 drawText("1.2.0   /   F5",x+w-.014f,y+.02f,.015f,MINT,2);
 drawRect(x+.009f,y+.061f,w-.018f,.063f,0x1B2C40ff);
 if(target>=0)snprintf(s,sizeof s,"%s   %.0f м  %s  %s",pts[target].type,dist,bearing(target),level(target));
 else snprintf(s,sizeof s,"%s",!opt.enabled?"Поиск выключен":!valid?status:"В радиусе поиска ничего нет");
 drawText(s,x+.017f,y+.067f,.018f,MINT,0);
 snprintf(s,sizeof s,"X %.0f    Y %.0f      /      Скрыто %u",player.x,player.y,opt.n);
 drawText(s,x+.017f,y+.094f,.014f,MUTED,0);
 const char*titles[]={"Поиск","Радиус","Уведомления","Мини-карта","Фильтры","Карта и находки","Вернуть последнюю","Авто • карточки (тест)"};
 for(int i=0;i<n;i++){
  const char *title=page?(i?groups[i-1]:"Все категории"):titles[i];
  const char *v="";
  if(page)v=i?onoff(opt.mask&(1u<<(i-1))):opt.mask==0?"Нет":opt.mask==((1u<<G)-1)?"Все":"Часть";
  else switch(i){
   case 0:v=onoff(opt.enabled);break;
   case 1:snprintf(value,sizeof value,"<  %d м  >",ranges[opt.radius]);v=value;break;
   case 2:v=onoff(opt.notify);break;
   case 3:v=pinOK?modes[opt.pin]:"Недоступна";break;
   case 4:snprintf(value,sizeof value,"%d / %d  >",__builtin_popcount(opt.mask),G);v=value;break;
   case 5:v="F6  >";break;
   case 6:v=opt.n?"Num 5":"-";break;
   case 7:v=autoReady?onoff(autoCards):"Недоступно";break;
  }
  if(page&&i){
   int g=i-1;
   snprintf(value,sizeof value,"%d/%d   %d%%    %s",found[g],totals[g],totals[g]?100*found[g]/totals[g]:0,v);v=value;
  }
  float yy=y+.138f+i*.035f;
  if(i==row){drawRect(x+.009f,yy-.004f,w-.018f,.033f,0x22414Dff);drawRect(x+.009f,yy-.004f,.002f,.033f,MINT);}
  if(page&&i)icon(TYPES+i-1,x+.025f,yy+.012f,.029f);
  drawText(title,x+(page&&i?.041f:.017f),yy,.018f,WHITE,0);drawText(v,x+w-.017f,yy,page?.015f:.017f,i==row?MINT:MUTED,2);
 }
 drawText("8 / 2   Выбор       4 / 6   Изменить",x+.016f,y+h-.067f,.015f,MUTED,0);
 drawText(failed?"Ошибка записи настроек":"5   Принять           0   Назад",x+.016f,y+h-.04f,.015f,failed?0xff9385ff:MUTED,0);
}
static void run(void){
 load();initStats();loadIcons();
 autoReady=nativeExists(INV)&&nativeExists(QTY);
 pinOK=nativeExists(ADD)&&nativeExists(DEL)&&nativeExists(HAS)&&nativeExists(BLIPPOS);
 ULONGLONG due=0;
 for(;;){
  ULONGLONG now=GetTickCount64();
  if(dirty||now>=due){
   valid=position();nearest(valid?player:(Vec){0});
   checkPickup(now);int next=count?list[0]:-1;
   target=next;
   if(requestMap&&valid&&radar){selectGPS();requestMap=0;}
   mark();dirty=0;due=now+200;
  }
  if(menu)panel();else if(radar)localMap();else notices(now);
  if(now<feedbackEnd){
   drawRect(.35f,.9f,.3f,.048f,BG);
   drawText(failed?"Ошибка записи настроек":feedback,.5f,.911f,.018f,MINT,1);
  }
  scriptWait(0);
 }
}
BOOL WINAPI DllMain(HMODULE h,DWORD why,LPVOID unused){
 if(why==DLL_PROCESS_ATTACH){mod=h;scriptRegister(h,run);keyboardHandlerRegister(key);}
 if(why==DLL_PROCESS_DETACH){keyboardHandlerUnregister(key);scriptUnregister(h);}
 return TRUE;
}
