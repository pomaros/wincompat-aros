/* relay LISTENPORT HOST PORT: forward TCP connections, one at a time, so a host on the network
 * can reach a loopback-only service of the Linux personality (the DevTools port). */
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
static char buf[65536];
int main(int argc,char **argv)
{
    if(argc<4){puts("usage: relay LISTENPORT HOST PORT");return 2;}
    int l=socket(AF_INET,SOCK_STREAM,0),one=1; setsockopt(l,SOL_SOCKET,SO_REUSEADDR,&one,sizeof one);
    struct sockaddr_in a={0}; a.sin_family=AF_INET; a.sin_port=htons(atoi(argv[1])); a.sin_addr.s_addr=INADDR_ANY;
    if(bind(l,(void *)&a,sizeof a)||listen(l,4)){printf("RELAY listen errno %d\n",errno);return 1;}
    puts("RELAY ready"); fflush(stdout);
    for(;;){
        int c=accept(l,NULL,NULL); if(c<0)continue;
        int s=socket(AF_INET,SOCK_STREAM,0); struct sockaddr_in t={0}; t.sin_family=AF_INET; t.sin_port=htons(atoi(argv[3])); inet_pton(AF_INET,argv[2],&t.sin_addr);
        if(connect(s,(void *)&t,sizeof t)){printf("RELAY connect errno %d\n",errno);fflush(stdout);close(s);close(c);continue;}
        struct pollfd p[2]={{c,POLLIN,0},{s,POLLIN,0}};
        for(int open=1;open;){
            if(poll(p,2,600000)<=0)break;
            for(int i=0;i<2&&open;++i) if(p[i].revents){ ssize_t n=read(p[i].fd,buf,sizeof buf); if(n<=0){open=0;break;}
                for(ssize_t o=0;o<n;){ssize_t w=write(p[1-i].fd,buf+o,n-o); if(w<=0){open=0;break;} o+=w;} }
        }
        close(s); close(c);
    }
}
