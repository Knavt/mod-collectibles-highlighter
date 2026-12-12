#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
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
typedef struct {float x,y; I id; int group; const char *type;} Point;
static const Point pts[]={
#include "points.inc"
};
static const char *groups[]={"Карточки","Коллекции и журналы","Морские находки","Пасхалки и искусство","Сканирование WAiNK","Тайники и ящики","Ограбления и сейфы","Встречи и задания","Трюки","Снаряжение","Спорт и досуг","Транспорт","Места и службы","Магазины и еда"};
enum {N=sizeof pts/sizeof *pts,G=sizeof groups/sizeof *groups};
static const int ranges[]={25,50,75,100,150,250};
static struct Prefs {I version,enabled,notify,pin,radius,mask,n,hidden[N];} opt={2,1,1,0,2,63,0,{0}};
static BYTE hidden[N];
static int target=-1,handle,shown=-1,page,row,menu,dirty=1,failed,pinOK,valid;
static Vec player;
static float dist;
static ULONGLONG until;
static int usable(Vec v){
 return isfinite(v.x)&&isfinite(v.y)&&isfinite(v.z)&&fabsf(v.x)<16000&&fabsf(v.y)<16000&&fabsf(v.z)<4000&&(v.x!=0||v.y!=0);
}
static float sq(float x){return x*x;}
static float delta(Vec a,Vec b){return sq(a.x-b.x)+sq(a.y-b.y);}
static int nearest(Vec v){
 if(!opt.enabled||!usable(v))return -1;
 float best=sq(ranges[opt.radius]);int pick=-1;
 for(int i=0;i<N;i++){
  const Point *p=pts+i;
  if(hidden[i]||!(opt.mask&(1u<<p->group)))continue;
  float q=sq(v.x-p->x)+sq(v.y-p->y);
  if(q<best||(q==best&&pick<0)){best=q;pick=i;}
 }
 dist=sqrtf(best);return pick;
}
static void save(void){
 FILE*f=_wfopen(path,L"wb");failed=!f;
 if(f){failed=fwrite(&opt,sizeof opt,1,f)!=1;failed|=fclose(f)!=0;}
}
static void load(void){
 DWORD n=GetModuleFileNameW(mod,path,MAX_PATH);
 if(!n||n>MAX_PATH-9){path[0]=0;return;}
 wcscat(path,L".nearby");
 FILE*f=_wfopen(path,L"rb");if(!f)return;
 static struct Prefs t;
 if(fread(&t,sizeof t,1,f)==1&&t.version==2&&t.n<=N&&t.radius<6){
  opt=t;
  for(I j=0;j<t.n;j++)for(int i=0;i<N;i++)if(pts[i].id==t.hidden[j]){hidden[i]=1;break;}
 }
 fclose(f);
}
static void key(DWORD k,WORD repeat,BYTE code,BOOL ext,BOOL alt,BOOL held,BOOL up){
 if(up||held||alt)return;
 if(k==VK_F5){menu=!menu;page=row=0;return;}
 if(!menu)return;
 int rows=page?G+1:7;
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
 case 3:opt.pin^=1;break;
 case 4:if(ok||!left){page=1;row=0;}return;
 case 5:if(!ok||target<0||dirty||opt.n>=N)return;
  hidden[target]=1;opt.hidden[opt.n++]=pts[target].id;break;
 case 6:if(!ok||!opt.n)return;
  --opt.n;for(int i=0;i<N;i++)if(pts[i].id==opt.hidden[opt.n])hidden[i]=0;break;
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
static int position(void){
 player=(Vec){0};
 if(!nativeExists(PED)){status="Нет PLAYER_PED_ID";return 0;}
 nativeInit(PED);U *r=nativeCall();
 if(!r||!(r[0]|r[1])){status="Персонаж ещё не загружен";return 0;}
 EntityRef ped={r[0],r[1]};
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
static int exists(void){
 if(!handle)return 0;
 nativeInit(HAS);nativePush64((I)handle);return nativeCall()[0]&255;
}
static void clear(void){
 if(exists()){
  _Alignas(16) U cell[2]={(I)handle,0};
  nativeInit(DEL);nativePush64((U)cell);nativeCall();
 }
 handle=0;shown=-1;
}
static void mark(void){
 if(!pinOK||!opt.pin||target<0){if(handle)clear();return;}
 if(shown!=target||!exists()){
  clear();const Point*p=pts+target;
  Vec v={p->x,p->y,player.z,0};U a[2];memcpy(a,&v,16);
  nativeInit(ADD);nativePush64(0x1857a152);nativePush64(a[0]);nativePush64(a[1]);
  handle=nativeCall()[0];shown=target;
 }
 if(!handle){pinOK=0;return;}
 nativeInit(BLIPPOS);nativePush64((I)handle);Vec b=readvec();
 if(!usable(b)||sq(b.x-pts[target].x)+sq(b.y-pts[target].y)>sq(3)){
  clear();pinOK=0;
 }
}
static const char*direction(void){
 if(dist<8)return "здесь";
 static const char *dirs[]={"С","СВ","В","ЮВ","Ю","ЮЗ","З","СЗ"};
 return dirs[((int)roundf(atan2f(pts[target].x-player.x,pts[target].y-player.y)*1.273239545f)+8)%8];
}
#define BG 0x101827ff
#define MINT 0x61E5C1ff
#define WHITE 0xF5F8FCff
#define MUTED 0xA6B7CDff
static const char*onoff(int b){return b?"Вкл":"Выкл";}
static void panel(void){
 blockGameInput(3);
 char s[160],value[48];int n=page?G+1:7;
 float x=.045f,y=.089f,w=.307f,h=.236f+n*.035f;
 drawRect(x,y,w,h,BG);drawRect(x,y,w,.004f,MINT);
 drawText(page?"Фильтры":"Рядом",x+.014f,y+.014f,.029f,WHITE,0);
 drawText("1.0.1   /   F5",x+w-.014f,y+.02f,.015f,MINT,2);
 drawRect(x+.009f,y+.061f,w-.018f,.063f,0x1B2C40ff);
 if(target>=0)snprintf(s,sizeof s,"%s    %.0f м   %s",pts[target].type,dist,direction());
 else snprintf(s,sizeof s,"%s",!opt.enabled?"Поиск выключен":!valid?status:"В радиусе поиска ничего нет");
 drawText(s,x+.017f,y+.067f,.018f,MINT,0);
 snprintf(s,sizeof s,"X %.0f    Y %.0f      /      Скрыто %u",player.x,player.y,opt.n);
 drawText(s,x+.017f,y+.094f,.014f,MUTED,0);
 const char*titles[]={"Поиск","Радиус","Уведомления","Метка на карте","Фильтры","Скрыть ближайшую","Вернуть последнюю"};
 for(int i=0;i<n;i++){
  const char *title=page?(i?groups[i-1]:"Все категории"):titles[i];
  const char *v="";
  if(page)v=i?onoff(opt.mask&(1u<<(i-1))):opt.mask==0?"Нет":opt.mask==((1u<<G)-1)?"Все":"Часть";
  else switch(i){
   case 0:v=onoff(opt.enabled);break;
   case 1:snprintf(value,sizeof value,"<  %d м  >",ranges[opt.radius]);v=value;break;
   case 2:v=onoff(opt.notify);break;
   case 3:v=pinOK?onoff(opt.pin):"Недоступна";break;
   case 4:snprintf(value,sizeof value,"%d / %d  >",__builtin_popcount(opt.mask),G);v=value;break;
   case 5:v=target<0?"-":"Num 5";break;
   case 6:v=opt.n?"Num 5":"-";break;
  }
  float yy=y+.138f+i*.035f;
  if(i==row){drawRect(x+.009f,yy-.004f,w-.018f,.033f,0x22414Dff);drawRect(x+.009f,yy-.004f,.002f,.033f,MINT);}
  drawText(title,x+.017f,yy,.018f,WHITE,0);drawText(v,x+w-.017f,yy,.017f,i==row?MINT:MUTED,2);
 }
 drawText("8 / 2   Выбор       4 / 6   Изменить",x+.016f,y+h-.067f,.015f,MUTED,0);
 drawText(failed?"Ошибка записи настроек":"5   Принять           0   Назад",x+.016f,y+h-.04f,.015f,failed?0xff9385ff:MUTED,0);
}
static void run(void){
 load();
 pinOK=nativeExists(ADD)&&nativeExists(DEL)&&nativeExists(HAS)&&nativeExists(BLIPPOS);
 ULONGLONG due=0,cooldown=0;
 for(;;){
  ULONGLONG now=GetTickCount64();
  if(dirty||now>=due){
   valid=position();int next=valid?nearest(player):-1;
   if(next<0)until=0;
   else if(dirty||(next!=target&&now>=cooldown)){until=now+4600;cooldown=now+8000;}
   target=next;mark();dirty=0;due=now+250;
  }
  if(menu)panel();
  else if(opt.notify&&target>=0&&now<until){
   char s[160];snprintf(s,sizeof s,"Рядом есть %s",pts[target].type);
   drawRect(.675f,.135f,.285f,.074f,BG);drawRect(.675f,.135f,.003f,.074f,MINT);
   drawText(s,.69f,.144f,.018f,WHITE,0);
   snprintf(s,sizeof s,"%.0f м    /    %s",dist,direction());
   drawText(s,.69f,.173f,.017f,MINT,0);drawText("F5   Меню",.947f,.174f,.015f,MUTED,2);
  }
  scriptWait(0);
 }
}
BOOL WINAPI DllMain(HMODULE h,DWORD why,LPVOID unused){
 if(why==DLL_PROCESS_ATTACH){mod=h;scriptRegister(h,run);keyboardHandlerRegister(key);}
 if(why==DLL_PROCESS_DETACH){keyboardHandlerUnregister(key);scriptUnregister(h);}
 return TRUE;
}
