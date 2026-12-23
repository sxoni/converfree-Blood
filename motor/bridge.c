#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#define N 32768
#define LIMIT 4096
static INIT_ONCE once=INIT_ONCE_STATIC_INIT;
static CRITICAL_SECTION cs;
static wchar_t *files[LIMIT];
static int count,state,cancelled,device;
static const char *engine="CPU (SVT-AV1)";
static HANDLE child;
static char msg[2048];
static BOOL CALLBACK init(PINIT_ONCE a,PVOID b,PVOID *c){(void)a;(void)b;(void)c;InitializeCriticalSection(&cs);return TRUE;}
static void lock(void){InitOnceExecuteOnce(&once,init,NULL,NULL);EnterCriticalSection(&cs);}
static void unlock(void){LeaveCriticalSection(&cs);}
static void message(const char *s){lock();strncpy_s(msg,sizeof(msg),s,_TRUNCATE);unlock();}
static int stopped(void){int x;lock();x=cancelled;unlock();return x;}
static wchar_t *copy(const wchar_t *s){size_t n=wcslen(s)+1;wchar_t *p=malloc(n*sizeof(wchar_t));if(p)memcpy(p,s,n*sizeof(wchar_t));return p;}
static uint64_t size_of(const wchar_t *p){WIN32_FILE_ATTRIBUTE_DATA d;if(!GetFileAttributesExW(p,GetFileExInfoStandard,&d))return 0;return ((uint64_t)d.nFileSizeHigh<<32)|d.nFileSizeLow;}
#include "setup.h"

static void progress(const wchar_t *path,int i,double pct){
 char name[1024],s[2048];const wchar_t *p=wcsrchr(path,L'\\');
 if(!WideCharToMultiByte(CP_UTF8,0,p?p+1:path,-1,name,sizeof(name),NULL,NULL))strcpy_s(name,sizeof(name),"video");
 if(pct<0)_snprintf_s(s,sizeof(s),_TRUNCATE,"%d/%d - %s - %s - procesando",i+1,count,name,engine);
 else _snprintf_s(s,sizeof(s),_TRUNCATE,"%d/%d - %s - %s - %.0f%%",i+1,count,name,engine,pct>99?99:pct);
 message(s);
}

static int probe(const wchar_t *codec){
 wchar_t exe[N],cmd[N+512],*p;DWORD n,code=1,result;HANDLE nul;STARTUPINFOW si;PROCESS_INFORMATION pi;
 SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
 n=GetModuleFileNameW(NULL,exe,N);p=wcsrchr(exe,L'\\');if(!n||n>=N||!p)return 0;
 p[1]=0;if(wcscat_s(exe,N,L"ffmpeg.exe")||GetFileAttributesW(exe)==INVALID_FILE_ATTRIBUTES)return 0;
 if(_snwprintf_s(cmd,N+512,_TRUNCATE,L"\"%s\" -hide_banner -loglevel error -nostdin -f lavfi -i color=s=1280x720:r=30 -frames:v 1 -pix_fmt nv12 -c:v %s -f null -",exe,codec)<0)return 0;
 nul=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(nul==INVALID_HANDLE_VALUE)return 0;
 ZeroMemory(&si,sizeof(si));si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=nul;si.hStdOutput=nul;si.hStdError=nul;ZeroMemory(&pi,sizeof(pi));
 lock();if(cancelled){unlock();CloseHandle(nul);return 0;}
 if(!CreateProcessW(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi)){unlock();CloseHandle(nul);return 0;}
 child=pi.hProcess;unlock();CloseHandle(pi.hThread);CloseHandle(nul);
 result=WaitForSingleObject(pi.hProcess,15000);
 if(result!=WAIT_OBJECT_0){TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,INFINITE);}
 GetExitCodeProcess(pi.hProcess,&code);lock();child=NULL;unlock();CloseHandle(pi.hProcess);
 return code==0&&!stopped();
}
static int convert(const wchar_t *input,const wchar_t *temp,int mode,int index,int gpu){
 wchar_t exe[N],cmd[N*3],filter[512],vopts[256],*p;DWORD n,got,code=1;HANDLE rd,wr,nul;
 SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};STARTUPINFOW si;PROCESS_INFORMATION pi;
 char line[4096],buf[1024];size_t len=0;double duration=0;
 n=GetModuleFileNameW(NULL,exe,N);p=wcsrchr(exe,L'\\');
 if(!n||n>=N||!p){message("No se pudo localizar la aplicación.");return 0;}
 p[1]=0;if(wcscat_s(exe,N,L"ffmpeg.exe")||GetFileAttributesW(exe)==INVALID_FILE_ATTRIBUTES){message("No se encontró ffmpeg.exe junto a la aplicación.");return 0;}
 if(mode==2)wcscpy_s(filter,512,L"scale=trunc(iw/2)*2:trunc(ih/2)*2");
 else _snwprintf_s(filter,512,_TRUNCATE,L"scale=w='min(iw,%d)':h='min(ih,%d)':force_original_aspect_ratio=decrease:force_divisible_by=2",mode==0?1280:1920,mode==0?720:1080);

 if(gpu==1)_snwprintf_s(vopts,256,_TRUNCATE,L"-c:v av1_nvenc -preset p5 -rc constqp -qp %d",mode==0?164:mode==1?140:120);
 else if(gpu==2)_snwprintf_s(vopts,256,_TRUNCATE,L"-c:v av1_qsv -preset medium -global_quality %d",mode==0?41:mode==1?35:30);
 else if(gpu==3)_snwprintf_s(vopts,256,_TRUNCATE,L"-c:v av1_amf -quality balanced -rc cqp -qp_i %d -qp_p %d",mode==0?164:mode==1?140:120,mode==0?164:mode==1?140:120);
 else _snwprintf_s(vopts,256,_TRUNCATE,L"-c:v libsvtav1 -preset 8 -crf %d",mode==0?41:mode==1?35:30);
 if(gpu==4){
  if(mode==2)wcscpy_s(filter,512,L"scale_cuda=trunc(iw/2)*2:trunc(ih/2)*2:format=nv12,hwdownload,format=nv12,format=yuv420p");
  else _snwprintf_s(filter,512,_TRUNCATE,L"scale_cuda=w='min(iw,%d)':h='min(ih,%d)':force_original_aspect_ratio=decrease:force_divisible_by=2:format=nv12,hwdownload,format=nv12,format=yuv420p",mode==0?1280:1920,mode==0?720:1080);
 }
 if(_snwprintf_s(cmd,N*3,_TRUNCATE,L"\"%s\" -hide_banner -nostdin -y %s -i \"%s\" -map 0:V:0 -map 0:a:0? -vf \"%s\" -fpsmax %d -pix_fmt %s %s -c:a libopus -b:a %dk -ac 1 -progress pipe:1 -nostats -f webm \"%s\"",exe,gpu==4?L"-hwaccel cuda -hwaccel_output_format cuda":L"",input,filter,mode==0?15:mode==1?24:30,gpu>0&&gpu<4?L"nv12":L"yuv420p",vopts,mode==0?28:mode==1?40:56,temp)<0){message("La ruta del archivo es demasiado larga.");return 0;}
 if(!CreatePipe(&rd,&wr,&sa,0)){message("No se pudo crear el canal de FFmpeg.");return 0;}
 SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0);
 nul=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
 if(nul==INVALID_HANDLE_VALUE){CloseHandle(rd);CloseHandle(wr);message("No se pudo iniciar FFmpeg.");return 0;}
 ZeroMemory(&si,sizeof(si));si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=nul;si.hStdOutput=wr;si.hStdError=wr;ZeroMemory(&pi,sizeof(pi));
 lock();
 if(cancelled){unlock();CloseHandle(rd);CloseHandle(wr);CloseHandle(nul);return 0;}
 if(!CreateProcessW(exe,cmd,NULL,NULL,TRUE,CREATE_NO_WINDOW,NULL,NULL,&si,&pi)){unlock();CloseHandle(rd);CloseHandle(wr);CloseHandle(nul);message("No se pudo ejecutar ffmpeg.exe.");return 0;}
 child=pi.hProcess;unlock();CloseHandle(pi.hThread);CloseHandle(wr);CloseHandle(nul);progress(input,index,-1);
 while(ReadFile(rd,buf,sizeof(buf),&got,NULL)&&got){DWORD i;for(i=0;i<got;i++){
  char c=buf[i];if(c=='\r'||c=='\n'){if(len){int h,m;double s;long long us;char *q;line[len]=0;
   q=strstr(line,"Duration: ");if(q&&sscanf_s(q,"Duration: %d:%d:%lf",&h,&m,&s)==3)duration=h*3600.0+m*60.0+s;
   if(sscanf_s(line,"out_time_us=%lld",&us)==1&&duration>0)progress(input,index,(double)us/1000000.0/duration*100.0);len=0;}}
  else if(len+1<sizeof(line))line[len++]=c;
 }}
 CloseHandle(rd);WaitForSingleObject(pi.hProcess,INFINITE);GetExitCodeProcess(pi.hProcess,&code);
 lock();child=NULL;unlock();CloseHandle(pi.hProcess);
 if(code&&!stopped())message("FFmpeg no pudo convertir el archivo. Verifica el formato y los códecs.");
 return code==0&&!stopped();
}
static DWORD WINAPI worker(LPVOID arg){
 int mode=(int)(intptr_t)arg,i,done=0,gpu=0,selected,mixed=0;uint64_t before=0,after=0;
 lock();selected=device;unlock();engine="CPU (SVT-AV1)";
 if(selected==3){gpu=4;engine="CUDA + CPU (SVT-AV1)";}
 if(selected==0||selected==2){
  message("Buscando GPU compatible con AV1...");
  if(probe(L"av1_nvenc")){gpu=1;engine="GPU (NVENC)";}
  else if(!stopped()&&probe(L"av1_qsv")){gpu=2;engine="GPU (QSV)";}
  else if(!stopped()&&probe(L"av1_amf")){gpu=3;engine="GPU (AMF)";}
  if(!gpu&&selected==2&&!stopped()){message("No hay GPU con AV1 funcional. Prueba Híbrido NVIDIA o CPU.");lock();state=3;unlock();return 0;}
 }
 for(i=0;i<count&&!stopped();i++){
  wchar_t dir[N],temp[N],stem[N],dest[N],*p,*dot;int suffix,moved=0;
  wcsncpy_s(dir,N,files[i],_TRUNCATE);p=wcsrchr(dir,L'\\');if(!p){message("No se pudo localizar la carpeta.");break;}*p=0;
  if(!GetTempFileNameW(dir,L"cwm",0,temp)){message("No se pudo crear un archivo temporal.");break;}
  if(!convert(files[i],temp,mode,i,gpu)){
   if(gpu&&selected==0&&!stopped()){
    DeleteFileW(temp);if(done)mixed=1;gpu=0;engine="CPU (SVT-AV1)";
    message("Falló la GPU. Reintentando con CPU...");
    if(!convert(files[i],temp,mode,i,gpu)){DeleteFileW(temp);break;}
   }else{DeleteFileW(temp);break;}
  }
  wcsncpy_s(stem,N,files[i],_TRUNCATE);p=wcsrchr(stem,L'\\');dot=wcsrchr(p?p+1:stem,L'.');if(dot)*dot=0;
  for(suffix=0;suffix<10000;suffix++){
   int n=suffix?_snwprintf_s(dest,N,_TRUNCATE,L"%s (%d).webm",stem,suffix):_snwprintf_s(dest,N,_TRUNCATE,L"%s.webm",stem);
   DWORD error;if(n<0)break;if(MoveFileW(temp,dest)){moved=1;break;}error=GetLastError();if(error!=ERROR_ALREADY_EXISTS&&error!=ERROR_FILE_EXISTS)break;
  }
  if(!moved){DeleteFileW(temp);message("No se pudo guardar el archivo convertido.");break;}
  before+=size_of(files[i]);after+=size_of(dest);done++;
 }
 lock();
 if(cancelled){state=4;_snprintf_s(msg,sizeof(msg),_TRUNCATE,"Cancelado - %d/%d archivos completados",done,count);}
 else if(done==count){double saved=before?(1.0-(double)after/(double)before)*100.0:0;state=2;_snprintf_s(msg,sizeof(msg),_TRUNCATE,"Listo - %d %s - %s %.1f%% - %s",done,done==1?"video":"videos",saved<0?"aumento":"ahorro",saved<0?-saved:saved,mixed?"GPU + CPU (SVT-AV1)":engine);}
 else state=3;
 unlock();return 0;
}
int curso_pick(void){
 OPENFILENAMEW ofn;wchar_t *selection,*p;int j,found;
 lock();if(state==1||state==5||state==6){unlock();return 0;}unlock();
 selection=calloc(N,sizeof(wchar_t));if(!selection){message("No hay memoria suficiente.");return 0;}
 ZeroMemory(&ofn,sizeof(ofn));ofn.lStructSize=sizeof(ofn);ofn.hwndOwner=GetActiveWindow();
 ofn.lpstrFilter=L"Videos\0*.mp4;*.mov;*.mkv;*.avi;*.webm;*.m4v;*.mpeg;*.mpg;*.wmv\0Todos los archivos\0*.*\0\0";
 ofn.lpstrFile=selection;ofn.nMaxFile=N;ofn.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
 if(!GetOpenFileNameW(&ofn)){free(selection);return 0;}
 lock();for(j=0;j<count;j++)free(files[j]);count=0;p=selection+wcslen(selection)+1;
 if(!*p){files[count]=copy(selection);if(files[count])count++;}
 else while(*p&&count<LIMIT){wchar_t path[N];if(_snwprintf_s(path,N,_TRUNCATE,L"%s\\%s",selection,p)>=0){files[count]=copy(path);if(files[count])count++;}p+=wcslen(p)+1;}
 found=count;state=0;_snprintf_s(msg,sizeof(msg),_TRUNCATE,"%d archivos seleccionados",count);unlock();free(selection);return found;
}
int curso_device(int value){lock();if(state==1||value<0||value>3){unlock();return 0;}device=value;unlock();return 1;}
int curso_start(int mode){
 HANDLE thread;lock();if(state==1||state==5||state==6||!count||mode<0||mode>2){unlock();return 0;}
 cancelled=0;state=1;strcpy_s(msg,sizeof(msg),"Preparando conversión...");
 thread=CreateThread(NULL,4194304,worker,(LPVOID)(intptr_t)mode,0,NULL);
 if(!thread){state=3;strcpy_s(msg,sizeof(msg),"No se pudo iniciar la conversión.");unlock();return 0;}
 CloseHandle(thread);unlock();return 1;
}
int curso_cancel(void){lock();if(state!=1){unlock();return 0;}cancelled=1;if(child)TerminateProcess(child,1);strcpy_s(msg,sizeof(msg),"Cancelando...");unlock();return 1;}
int curso_status(void){int s;lock();s=state;unlock();return s;}
uint64_t curso_name(unsigned char *dst,size_t cap){size_t n;lock();n=strlen(msg);if(dst&&cap){size_t k=n<cap-1?n:cap-1;memcpy(dst,msg,k);dst[k]=0;}unlock();return (uint64_t)n;}
