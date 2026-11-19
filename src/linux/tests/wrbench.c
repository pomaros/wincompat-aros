/* wrbench DIR: file write costs through the Linux personality, one line per pattern. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec/1e9;}
static char buf[1<<20];
static void seq(const char *dir,const char *label,size_t chunk,size_t total,int positioned,int sync_each)
{
    char p[512]; snprintf(p,sizeof p,"%s/wrbench.tmp",dir);
    double t0=now(); int fd=open(p,O_CREAT|O_TRUNC|O_WRONLY,0644); if(fd<0){printf("WRBENCH %s open errno %d\n",label,errno);return;}
    double t1=now(); size_t done=0; long calls=0;
    while(done<total){ ssize_t w=positioned?pwrite(fd,buf,chunk,done):write(fd,buf,chunk); if(w<=0){printf("WRBENCH %s write errno %d\n",label,errno);break;} done+=w; ++calls; if(sync_each)fsync(fd); }
    double t2=now(); close(fd); double t3=now(); unlink(p); double t4=now();
    printf("WRBENCH %-22s %6.1f MiB/s  %7.1f us/call  open %.1f ms close %.1f ms unlink %.1f ms\n",label,done/1048576.0/(t2-t1),(t2-t1)*1e6/calls,(t1-t0)*1e3,(t3-t2)*1e3,(t4-t3)*1e3);
}
int main(int argc,char **argv)
{
    const char *dir=argc>1?argv[1]:"/tmp"; memset(buf,0x5a,sizeof buf);
    seq(dir,"write 1 MiB chunks",1<<20,64<<20,0,0);
    seq(dir,"write 64 KiB chunks",65536,64<<20,0,0);
    seq(dir,"write 4 KiB chunks",4096,16<<20,0,0);
    seq(dir,"pwrite 64 KiB chunks",65536,64<<20,1,0);
    seq(dir,"pwrite 4 KiB chunks",4096,8<<20,1,0);
    seq(dir,"write 64 KiB + fsync",65536,8<<20,0,1);
    char p[512]; double t0=now(); int n=200;
    for(int i=0;i<n;++i){ snprintf(p,sizeof p,"%s/wrbench-%d.tmp",dir,i); int fd=open(p,O_CREAT|O_TRUNC|O_WRONLY,0644); if(fd<0){printf("WRBENCH small open errno %d\n",errno);return 1;} write(fd,buf,65536); close(fd); }
    double t1=now(); struct stat st; for(int i=0;i<n;++i){ snprintf(p,sizeof p,"%s/wrbench-%d.tmp",dir,i); stat(p,&st); }
    double t2=now(); for(int i=0;i<n;++i){ snprintf(p,sizeof p,"%s/wrbench-%d.tmp",dir,i); unlink(p); }
    double t3=now();
    printf("WRBENCH 200 files of 64 KiB: create+write+close %.2f ms each, stat %.3f ms, unlink %.2f ms\n",(t1-t0)*1e3/n,(t2-t1)*1e3/n,(t3-t2)*1e3/n);
    return 0;
}
