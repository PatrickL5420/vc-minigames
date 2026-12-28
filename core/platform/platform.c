// What Box2D asks of the system, for one thread and no clock (replaces its timer.c).
#include "core.h"
#include <stdlib.h>
static int dummy;
uint64_t b2GetTicks(void){return 0;} float b2GetMilliseconds(uint64_t t){return 0;} float b2GetMillisecondsAndReset(uint64_t*t){return 0;} void b2Yield(void){}
b2Mutex*b2CreateMutex(void){return (b2Mutex*)&dummy;} void b2DestroyMutex(b2Mutex*m){} void b2LockMutex(b2Mutex*m){} void b2UnlockMutex(b2Mutex*m){}
b2Semaphore*b2CreateSemaphore(int c){return (b2Semaphore*)&dummy;} void b2DestroySemaphore(b2Semaphore*s){} void b2WaitSemaphore(b2Semaphore*s){} void b2SignalSemaphore(b2Semaphore*s){}
b2Thread*b2CreateThread(b2ThreadFunction*f,void*c,const char*n){abort();} void b2JoinThread(b2Thread*t){}
uint32_t b2Hash(uint32_t h,const uint8_t*d,int c){for(int i=0;i<c;i++)h=(h<<5)+h+d[i];return h;}
