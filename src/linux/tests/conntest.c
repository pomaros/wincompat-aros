/* conntest HOST PORT [BYTES]: blocking connect, then an HTTP GET and a timed read. */
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
int main(int argc,char **argv)
{
    const char *host=argc>1?argv[1]:"example.com",*port=argc>2?argv[2]:"80",*path=argc>3?argv[3]:"/";
    struct addrinfo hints={0},*res; hints.ai_family=AF_INET; hints.ai_socktype=SOCK_STREAM;
    double t0=now();
    int rc=getaddrinfo(host,port,&hints,&res);
    if(rc){printf("CONNTEST resolve failed %d\n",rc);return 1;}
    printf("CONNTEST resolved in %.3f s\n",now()-t0);
    int s=socket(AF_INET,SOCK_STREAM,0);
    double t1=now();
    rc=connect(s,res->ai_addr,res->ai_addrlen);
    printf("CONNTEST blocking connect rc=%d errno=%d (%s) in %.3f s\n",rc,rc?errno:0,rc?strerror(errno):"ok",now()-t1);
    if(rc)return 1;
    char req[512]; int n=snprintf(req,sizeof req,"GET %s HTTP/1.0\r\nHost: %s\r\nUser-Agent: conntest\r\n\r\n",path,host);
    if(strcmp(port,"80")){printf("CONNTEST connected, no request on this port\n");return 0;}
    if(send(s,req,n,0)!=n){printf("CONNTEST send failed %d\n",errno);return 1;}
    static char buf[65536]; long total=0; double t2=now(),first=0;
    for(;;){ long got=recv(s,buf,sizeof buf,0); if(got<=0){ if(got<0)printf("CONNTEST recv errno %d\n",errno); break;} if(!total)first=now()-t2; total+=got; }
    double dt=now()-t2;
    printf("CONNTEST %ld bytes in %.3f s (first byte %.3f s), %.0f KiB/s\n",total,dt,first,dt>0?total/1024.0/dt:0);
    return 0;
}
