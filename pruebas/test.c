#include "../motor/bridge.c"
int main(void){
 wchar_t path[N];
 GetFullPathNameW(L"pruebas\\curso_sintetico.mp4",N,path,NULL);
 files[0]=copy(path);count=1;
 if(!curso_start(0))return 1;
 while(curso_status()==1)Sleep(100);
 puts(msg);return curso_status()!=2;
}