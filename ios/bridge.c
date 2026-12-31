#include "WishesTrace.h"
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/stat.h>
#define SDL_MAIN_HANDLED
#include "SDL.h"
extern int SDL_main(int,char**);
typedef struct{void *where; uintptr_t value; size_t size;} Fix;
extern const Fix begin[] __asm("section$start$__DATA$__wfix");
extern const Fix end[] __asm("section$end$__DATA$__wfix");
int padcheck;
// Interactive gameplay uses the OS random source. Automated runs retain their
// original stream unless the isolated encounter check opts into the live path.
int wishes_live_wild;
uint32_t wishes_wild_seed(void) { return arc4random(); }
static int play(int argc,char**argv){
 char dir[1024]; snprintf(dir,sizeof(dir),"%s/Documents",getenv("HOME"));
 int displayTest=argc==2 && !strcmp(argv[1],"refreshcheck");
 if (displayTest || (argc==2 && !strcmp(argv[1],"battlecheck"))) {
   // Explicit development replay. Never fall back to the player's directory.
   int n=snprintf(dir,sizeof(dir),"%s/tmp/WishesQA9",getenv("HOME"));
   if (n<0 || (size_t)n>=sizeof(dir) || chdir(dir)!=0 ||
       access("check.replay",R_OK) || access("pokeemerald.sav",R_OK)) {
     wishes_trace("battlecheck fixture missing");
     exit(2);
   }
   freopen("startup.txt","w",stderr);setbuf(stderr,NULL);
   for(const Fix*f=begin;f<end;f++)memcpy(f->where,&f->value,f->size);
   const char *live = getenv("WISHES_LIVE_WILD");
   wishes_live_wild = live && !strcmp(live,"1");
   wishes_trace("battlecheck isolated start live_wild=%d",wishes_live_wild);
   char*test[]={argv[0],"--data-dir",dir,"--replay","check.replay","--out",dir,
                "--unthrottled","--headless","--silent",NULL};
   /* On-device presentation test uses the disposable replay at normal
    * speed, with a visible drawable and the regular audio clock. */
   if (displayTest) test[7]=NULL;
   int result=SDL_main(displayTest ? 7 : 10,test);
   wishes_trace("battlecheck exit=%d",result);
   exit(result);
 }
 chdir(dir);
 freopen("startup.txt","w",stderr);setbuf(stderr,NULL);
 wishes_trace("engine start fixes=%ld",(long)(end-begin));
 fprintf(stderr,"Wishes iOS start %ld\n",(long)(end-begin));
 for(const Fix*f=begin;f<end;f++)memcpy(f->where,&f->value,f->size);
 int history=argc>1 && (!strcmp(argv[1],"historycheck")||!strcmp(argv[1],"historyload"));
 if(history || (argc>1 && (!strcmp(argv[1],"savecheck")||!strcmp(argv[1],"loadcheck")))){
   char *profile=history?"HistoryQA2":"Test";
   mkdir(profile,0700);
   char path[2048];snprintf(path,sizeof(path),"%s%s.replay",SDL_GetBasePath(),(!strcmp(argv[1],"savecheck")||!strcmp(argv[1],"historycheck"))?"save":"continue");
   char*test[]={argv[0],"--data-dir",profile,"--replay",path,"--out",profile,"--unthrottled","--headless","--silent",NULL};
   return SDL_main(10,test);
 }
 padcheck=argc>1 && !strcmp(argv[1],"chordcheck")?2:argc>1 && !strcmp(argv[1],"padcheck");
 if (padcheck==2) { mkdir("Test",0700); snprintf(dir,sizeof(dir),"Test"); }
 wishes_live_wild = !padcheck;
 wishes_trace("visible encounter live_wild=%d",wishes_live_wild);
 char*args[]={argv[0],"--data-dir",dir,NULL};
 return SDL_main(3,args);
}
int main(int argc,char**argv){return SDL_UIKitRunApp(argc,argv,play);}
