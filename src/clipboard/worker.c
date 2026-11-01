/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#include "worker.h"
#include "text.h"
#include <proto/exec.h>
#include <exec/io.h>
#include <devices/clipboard.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#define TEXT_LIMIT (1024u*1024u)
#define NATIVE_LIMIT (4u*1024u*1024u)
struct pc_worker {
    pthread_mutex_t mutex;
    pthread_cond_t condition;
    pthread_t thread;
    char *path;
    unsigned unit, stop, cancel, operation;
    uint64_t next_job;
    struct pc_worker_result result;
    unsigned char *input, *output;
    size_t input_bytes;
    struct IOClipReq *io;
};
static int command(struct IOClipReq *io,unsigned op,void *data,unsigned bytes)
{
    io->io_Command=op;io->io_Data=(STRPTR)data;io->io_Length=bytes;
    return !DoIO((struct IORequest *)io) && !io->io_Error;
}
static unsigned cancelled(struct pc_worker *w)
{
    unsigned result;pthread_mutex_lock(&w->mutex);result=w->cancel || w->stop;
    pthread_mutex_unlock(&w->mutex);return result;
}
static void retry_abort(struct pc_worker *w)
{
    /* Called with the lifecycle mutex held: the worker cannot retire its
     * request until AbortIO returns. The qualified driver uses AttemptSemaphore. */
    if(w->result.io_active && w->io && (w->cancel || w->stop))AbortIO((struct IORequest *)w->io);
}
static int read_block(struct pc_worker *w,void *data,unsigned bytes)
{
    int success;
    pthread_mutex_lock(&w->mutex);
    if(w->cancel || w->stop){pthread_mutex_unlock(&w->mutex);return PCW_CANCELLED;}
    w->result.io_active=1;pthread_mutex_unlock(&w->mutex);
    success=command(w->io,CMD_READ,data,bytes);
    pthread_mutex_lock(&w->mutex);w->result.io_active=0;
    int result=!success?(w->cancel || w->stop?PCW_CANCELLED:PCW_IO):PCW_OK;
    pthread_mutex_unlock(&w->mutex);return result;
}
static int finish_read(struct pc_worker *w)
{
    if(w->io->io_ClipID<=0)return 1;
    /* clipboard.device honors io_Offset, including a seek past EOF. Complete
     * the retained session without scanning an oversized or rejected stream. */
    w->io->io_Offset=UINT32_MAX;
    return command(w->io,CMD_READ,NULL,0) && w->io->io_ClipID==-1;
}
static int import_text(struct pc_worker *w,unsigned char **output,size_t *bytes,int32_t *version)
{
    unsigned char *raw=malloc(NATIVE_LIMIT),*decoded=NULL;
    size_t used=0,needed=0;int result=PCW_MEMORY,eof=0;
    if(!raw)return result;
    w->io->io_ClipID=0;w->io->io_Offset=0;
    while(used<NATIVE_LIMIT) {
        unsigned count=(unsigned)(NATIVE_LIMIT-used);if(count>4096)count=4096;
        result=read_block(w,raw+used,count);if(result)goto done;
        if(w->io->io_Actual>count){result=PCW_IO;goto done;}
        if(!w->io->io_Actual){eof=w->io->io_ClipID==-1;break;}
        unsigned received=w->io->io_Actual;
        if(!used) {
            LONG read_id=w->io->io_ClipID;
            if(!command(w->io,CBD_CURRENTWRITEID,NULL,0)){result=PCW_IO;goto done;}
            *version=w->io->io_ClipID;w->io->io_ClipID=read_id;
        }
        used+=received;
    }
    if(!eof && used==NATIVE_LIMIT) {
        unsigned char extra;
        result=read_block(w,&extra,1);if(result)goto done;
        eof=!w->io->io_Actual && w->io->io_ClipID==-1;
        if(!eof){result=PCW_LIMIT;goto done;}
    }
    if(!eof){result=PCW_IO;goto done;}
    if(cancelled(w)){result=PCW_CANCELLED;goto done;}
    if(pc_text_import(raw,used,NULL,0,&needed)!=PC_TEXT_SMALL){result=PCW_TEXT;goto done;}
    if(needed>TEXT_LIMIT){result=PCW_LIMIT;goto done;}
    decoded=malloc(needed);if(!decoded){result=PCW_MEMORY;goto done;}
    if(pc_text_import(raw,used,decoded,needed,&needed)!=PC_TEXT_OK){result=PCW_TEXT;goto done;}
    *output=decoded;decoded=NULL;*bytes=needed;result=PCW_OK;
done:
    if(!finish_read(w))result=PCW_IO;
    free(raw);free(decoded);return result;
}
static int export_text(struct pc_worker *w,size_t *substitutions,int32_t *version,unsigned *committed)
{
    unsigned char *raw=NULL;size_t needed=0;int result=PCW_TEXT;
    if(pc_text_export(w->input,w->input_bytes,NULL,0,&needed,substitutions)!=PC_TEXT_SMALL)return result;
    if(needed>NATIVE_LIMIT)return PCW_LIMIT;
    raw=malloc(needed);if(!raw)return PCW_MEMORY;
    if(pc_text_export(w->input,w->input_bytes,raw,needed,&needed,substitutions)!=PC_TEXT_OK)goto done;
    if(cancelled(w)){result=PCW_CANCELLED;goto done;}
    w->io->io_ClipID=0;w->io->io_Offset=0;
    result=PCW_IO;
    int written=command(w->io,CMD_WRITE,raw,(unsigned)needed) && w->io->io_Actual==needed;
    LONG id=w->io->io_ClipID;
    /* Close any retained writer session even after a partial/error write. A
     * failed publication is reported as I/O failure, never clipboard success. */
    int updated=id>0 && command(w->io,CMD_UPDATE,NULL,0) && w->io->io_ClipID==-1;
    if(written && updated){*version=id;*committed=1;result=PCW_OK;}
done:
    free(raw);return result;
}
static void *run_worker(void *opaque)
{
    struct pc_worker *w=opaque;
    struct MsgPort *port=CreateMsgPort();
    struct IOClipReq *io=port?(struct IOClipReq *)CreateIORequest(port,sizeof(*io)):NULL;
    int opened=io && !OpenDevice((CONST_STRPTR)w->path,w->unit,(struct IORequest *)io,0);
    pthread_mutex_lock(&w->mutex);
    w->io=io;w->result.native_task=(uintptr_t)FindTask(NULL);
    w->result.native_request=(uintptr_t)io;w->result.reply_task_address=port?(uintptr_t)&port->mp_SigTask:0;
    w->result.ports=!!port;w->result.requests=!!io;w->result.devices=!!opened;
    if(!opened || !port || port->mp_SigTask!=FindTask(NULL)) {
        w->result.status=PCW_IO;pthread_mutex_unlock(&w->mutex);goto cleanup;
    }
    w->result.state=PCW_IDLE;
    while(!w->stop) {
        while(!w->stop && w->result.state!=PCW_BUSY)pthread_cond_wait(&w->condition,&w->mutex);
        if(w->stop)break;
        pthread_mutex_unlock(&w->mutex);
        unsigned char *output=NULL;size_t bytes=0,substitutions=0;int32_t version=0;unsigned committed=0;
        int status=w->operation==PCW_IMPORT?import_text(w,&output,&bytes,&version):export_text(w,&substitutions,&version,&committed);
        pthread_mutex_lock(&w->mutex);
        free(w->input);w->input=NULL;w->input_bytes=0;
        w->output=output;w->result.bytes=bytes;w->result.substitutions=substitutions;
        w->result.version=version;w->result.committed=committed;w->result.status=(unsigned)status;
        w->result.state=PCW_COMPLETE;
    }
    pthread_mutex_unlock(&w->mutex);
cleanup:
    /* No mutex is held over device cleanup; io_active is already clear. Stop
     * polling can no longer call AbortIO, and join guards code/data lifetime. */
    if(opened)CloseDevice((struct IORequest *)io);
    if(io)DeleteIORequest((struct IORequest *)io);
    if(port)DeleteMsgPort(port);
    pthread_mutex_lock(&w->mutex);
    w->io=NULL;w->result.native_request=0;w->result.reply_task_address=0;
    w->result.ports=w->result.requests=w->result.devices=0;
    free(w->input);w->input=NULL;free(w->output);w->output=NULL;w->result.bytes=0;
    w->result.state=PCW_STOPPED;pthread_mutex_unlock(&w->mutex);return NULL;
}
struct pc_worker *pc_worker_create(const char *path,unsigned unit)
{
    if(!path || !*path || strlen(path)>1024)return NULL;
    struct pc_worker *w=calloc(1,sizeof(*w));if(!w)return NULL;
    w->path=malloc(strlen(path)+1);if(!w->path){free(w);return NULL;}strcpy(w->path,path);
    w->unit=unit;w->next_job=1;w->result.state=PCW_STARTING;
    if(pthread_mutex_init(&w->mutex,NULL))goto fail;
    if(pthread_cond_init(&w->condition,NULL)){pthread_mutex_destroy(&w->mutex);goto fail;}
    if(pthread_create(&w->thread,NULL,run_worker,w)) {
        pthread_cond_destroy(&w->condition);pthread_mutex_destroy(&w->mutex);goto fail;
    }
    return w;
fail:
    free(w->path);free(w);return NULL;
}
int pc_worker_submit(struct pc_worker *w,unsigned operation,const void *input,size_t bytes,uint64_t *job)
{
    if(!w || !job || (operation!=PCW_IMPORT && operation!=PCW_EXPORT) || bytes>TEXT_LIMIT ||
       (operation==PCW_IMPORT && (input || bytes)) || (operation==PCW_EXPORT && (!input || bytes<2)))return PCW_INVALID;
    unsigned char *copy=NULL;
    if(bytes){copy=malloc(bytes);if(!copy)return PCW_MEMORY;memcpy(copy,input,bytes);}
    pthread_mutex_lock(&w->mutex);
    if(w->result.state!=PCW_IDLE || w->stop || !w->next_job) {
        pthread_mutex_unlock(&w->mutex);free(copy);return PCW_OCCUPIED;
    }
    w->input=copy;w->input_bytes=bytes;w->operation=operation;w->cancel=0;
    w->result.job=w->next_job++;w->result.bytes=w->result.substitutions=0;
    w->result.status=w->result.committed=0;w->result.version=0;w->result.state=PCW_BUSY;
    *job=w->result.job;pthread_cond_signal(&w->condition);pthread_mutex_unlock(&w->mutex);return PCW_OK;
}
int pc_worker_poll(struct pc_worker *w,struct pc_worker_result *result)
{
    if(!w || !result)return PCW_INVALID;
    pthread_mutex_lock(&w->mutex);retry_abort(w);*result=w->result;
    pthread_mutex_unlock(&w->mutex);return PCW_OK;
}
int pc_worker_cancel(struct pc_worker *w,uint64_t job)
{
    if(!w)return PCW_INVALID;
    pthread_mutex_lock(&w->mutex);
    if(w->result.job!=job || w->result.state!=PCW_BUSY) {pthread_mutex_unlock(&w->mutex);return PCW_INVALID;}
    w->cancel=1;retry_abort(w);pthread_mutex_unlock(&w->mutex);return PCW_OK;
}
int pc_worker_collect(struct pc_worker *w,uint64_t job,void *data,size_t capacity,struct pc_worker_result *result)
{
    if(!w || !result)return PCW_INVALID;
    pthread_mutex_lock(&w->mutex);
    if(w->result.state!=PCW_COMPLETE || w->result.job!=job){pthread_mutex_unlock(&w->mutex);return PCW_INVALID;}
    *result=w->result;
    if(capacity<w->result.bytes){pthread_mutex_unlock(&w->mutex);return PCW_SMALL;}
    if(w->result.bytes && !data){pthread_mutex_unlock(&w->mutex);return PCW_INVALID;}
    if(w->result.bytes)memcpy(data,w->output,w->result.bytes);
    free(w->output);w->output=NULL;w->result.bytes=0;w->result.state=PCW_IDLE;
    pthread_mutex_unlock(&w->mutex);return PCW_OK;
}
int pc_worker_stop(struct pc_worker *w)
{
    if(!w)return PCW_INVALID;
    pthread_mutex_lock(&w->mutex);w->stop=1;w->cancel=1;retry_abort(w);
    pthread_cond_signal(&w->condition);pthread_mutex_unlock(&w->mutex);return PCW_OK;
}
int pc_worker_join(struct pc_worker *w)
{
    if(!w)return PCW_INVALID;
    pthread_mutex_lock(&w->mutex);unsigned stopped=w->result.state==PCW_STOPPED;pthread_mutex_unlock(&w->mutex);
    if(!stopped)return PCW_OCCUPIED;
    if(pthread_join(w->thread,NULL))return PCW_IO;
    pthread_cond_destroy(&w->condition);pthread_mutex_destroy(&w->mutex);
    free(w->path);free(w);return PCW_OK;
}
