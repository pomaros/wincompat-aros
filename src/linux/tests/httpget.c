/* httpget HOST PORT PATH: blocking connect, HTTP/1.1 GET with Connection: close, body to stdout. */
#include <errno.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
int main(int argc,char **argv)
{
    const char *host=argc>1?argv[1]:"127.0.0.1",*port=argc>2?argv[2]:"9222",*path=argc>3?argv[3]:"/json/list";
    struct addrinfo hints={0},*res; hints.ai_family=AF_INET; hints.ai_socktype=SOCK_STREAM;
    if(getaddrinfo(host,port,&hints,&res)){puts("HTTPGET resolve failed");return 1;}
    int s=socket(AF_INET,SOCK_STREAM,0);
    struct timeval tv={8,0}; setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&tv,sizeof tv);
    fcntl(s,F_SETFL,fcntl(s,F_GETFL)|O_NONBLOCK);
    if(connect(s,res->ai_addr,res->ai_addrlen)&&errno!=EINPROGRESS){printf("HTTPGET connect errno %d (%s)\n",errno,strerror(errno));return 1;}
    struct pollfd pf={s,POLLOUT,0};
    if(poll(&pf,1,5000)!=1){puts("HTTPGET connect timeout");return 1;}
    int err=0; socklen_t el=sizeof err; getsockopt(s,SOL_SOCKET,SO_ERROR,&err,&el);
    if(err){printf("HTTPGET connect error %d (%s)\n",err,strerror(err));return 1;}
    fcntl(s,F_SETFL,fcntl(s,F_GETFL)&~O_NONBLOCK);
    char req[1024]; int n=snprintf(req,sizeof req,"GET %s HTTP/1.1\r\nHost: %s:%s\r\nConnection: close\r\n\r\n",path,host,port);
    if(send(s,req,n,0)!=n){printf("HTTPGET send errno %d\n",errno);return 1;}
    static char buf[65536]; long total=0;
    for(;;){ long got=recv(s,buf,sizeof buf,0); if(got<=0){ if(got<0)printf("\nHTTPGET recv errno %d after %ld bytes\n",errno,total); break;} fwrite(buf,1,got,stdout); total+=got; }
    printf("\nHTTPGET %ld bytes\n",total);
    return 0;
}
