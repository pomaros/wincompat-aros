/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include <stdio.h>
#include <unistd.h>
#include <sys/epoll.h>
int main(void) {
 int failed=0;
 int ep=epoll_create1(0),p[2];struct epoll_event ev={.events=EPOLLIN,.data.u64=17},out[4];
 if(ep<0||pipe(p)||epoll_ctl(ep,EPOLL_CTL_ADD,p[0],&ev))return 1;
 int d=dup(p[0]);if(d<0||close(p[0])||write(p[1],"a",1)!=1)return 2;
 int n=epoll_wait(ep,out,4,0);
 if(n!=1||out[0].data.u64!=17){printf("EPOLL FAIL duplicate retained: events=%d\n",n);failed=1;}
 if(close(d)||close(p[1]))return 4;
 for(int i=0;i<100;i++) {
  if(pipe(p)||write(p[1],"b",1)!=1)return 5;
  n=epoll_wait(ep,out,4,0);
  if(n){printf("EPOLL FAIL stale watch after reuse: events=%d\n",n);return 6;}
  ev.data.u64=i+100;
  if(epoll_ctl(ep,EPOLL_CTL_ADD,p[0],&ev)||epoll_wait(ep,out,4,0)!=1||out[0].data.u64!=ev.data.u64)return 7;
  if(close(p[0])||close(p[1]))return 8;
 }
 close(ep);if(failed)return 3;puts("EPOLL-LIFETIME PASS duplicates and closed-file reuse");return 0;
}
