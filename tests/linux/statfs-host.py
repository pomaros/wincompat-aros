#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Exercise the production statfs conversion with modeled volume queries."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', required=True, type=Path)
a = p.parse_args()
a.out.mkdir(parents=True, exist_ok=False)
source = Path(__file__).resolve().parents[2] / 'src/linux/fs.c'
text = source.read_text()
function = text[text.index('long fs_statfs('):text.index('/* ---- directories', text.index('long fs_statfs('))]
prefix = r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* Model the selected AROS64 ABI, whose block counters are signed64. The
 * macOS host's statvfs uses different counter widths and is not this ABI. */
struct statvfs { unsigned long f_frsize; int64_t f_blocks, f_bfree, f_bavail; };
#define MAX_PATH 1024
#define LX_EIO 5
#define LX_ENOENT 2
enum { F_DISK, F_DIR, F_MEM, F_PROCDIR };
struct proc { int unused; };
struct file { int type; char path[MAX_PATH]; };
static const char *root = "VMWORK0:linux";
static struct statvfs volume;
static int queries, fail_query;
static int mock_statvfs(const char *path, struct statvfs *out)
{ assert(!strcmp(path, root)); ++queries; *out=volume; return fail_query; }
#define statvfs(path, out) mock_statvfs(path, out)
static int is_mem_path(const char *path) { return !strncmp(path,"/tmp",4); }
static int dev_kind(const char *path) { return !strcmp(path,"/dev") || !strcmp(path,"/proc") || !strcmp(path,"/sys"); }
static long path_resolve(struct proc *p,int fd,const char *path,char *out,int follow)
{ (void)p; assert(fd==-100 && follow==1); strcpy(out,path); return !strcmp(path,"/resolve-fail")?-2:0; }
static long fs_stat_path(struct proc *p,int fd,const char *path,int flags,unsigned char *out)
{ (void)p;(void)out;assert(fd==-100 && flags==0);return !strcmp(path,"/missing")?-2:0; }
'''
checks = r'''
int main(void)
{
 struct proc p={0}; uint64_t s[15];
 volume.f_frsize=32768;volume.f_blocks=4194304;volume.f_bfree=4046173;volume.f_bavail=4000000;
 assert(!fs_statfs(&p,NULL,"/",s));
 assert(queries==1 && s[0]==0 && s[1]==32768 && s[2]==4194304 && s[3]==4046173 && s[4]==4000000);
 assert(s[5]==0 && s[6]==0 && s[7]==0 && s[8]==255 && s[9]==32768 && s[10]==0);
 assert(s[1]*s[2]==(128ULL<<30));
 struct file f={.type=F_DISK};strcpy(f.path,"/removed-open-file");
 assert(!fs_statfs(&p,&f,NULL,s) && queries==2 && s[2]==4194304);
 f.type=F_DIR;strcpy(f.path,"/directory");assert(!fs_statfs(&p,&f,NULL,s) && queries==3);
 assert(!fs_statfs(&p,NULL,"/tmp",s) && queries==3 && s[0]==0x01021994);
 f.type=F_MEM;assert(!fs_statfs(&p,&f,NULL,s) && queries==3);
 assert(!fs_statfs(&p,NULL,"/proc/maps",s) && queries==3);
 assert(fs_statfs(&p,NULL,"/missing",s)==-2 && queries==3);
 assert(fs_statfs(&p,NULL,"/resolve-fail",s)==-2 && queries==3);
 assert(fs_statfs(&p,NULL,"",s)==-2 && queries==3);
 fail_query=1;assert(fs_statfs(&p,NULL,"/",s)==-5);fail_query=0;
 volume.f_frsize=0;assert(fs_statfs(&p,NULL,"/",s)==-5);volume.f_frsize=32768;
 volume.f_bfree=volume.f_blocks+1;assert(fs_statfs(&p,NULL,"/",s)==-5);volume.f_bfree=4046173;
 volume.f_bavail=volume.f_bfree+1;assert(fs_statfs(&p,NULL,"/",s)==-5);volume.f_bavail=4000000;
 volume.f_blocks=-1;assert(fs_statfs(&p,NULL,"/",s)==-5);volume.f_blocks=4194304;
 volume.f_bfree=-1;assert(fs_statfs(&p,NULL,"/",s)==-5);volume.f_bfree=4046173;
 volume.f_bavail=-1;assert(fs_statfs(&p,NULL,"/",s)==-5);volume.f_bavail=4000000;
 volume.f_blocks=INT64_MAX;assert(fs_statfs(&p,NULL,"/",s)==-5);
 puts("STATFS_HOST PASS disk counters, descriptor ownership, namespace and malformed provider controls");
 return 0;
}
'''
results = {}
for name, body in [('actual', function), ('fixed-count-mutant', function.replace('result[2] = volume.f_blocks;', 'result[2] = 1 << 24;'))]:
    c = a.out / (name + '.c')
    exe = a.out / name
    c.write_text(prefix + body + checks)
    command = ['clang', '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-O1', '-g',
               '-fsanitize=address,undefined', str(c), '-o', str(exe)]
    subprocess.run(command, check=True, capture_output=True, text=True)
    r = subprocess.run([str(exe)], capture_output=True, text=True)
    (a.out / (name + '.log')).write_text(r.stdout + r.stderr)
    assert (r.returncode == 0) == (name == 'actual'), name
    results[name] = r.returncode
(a.out / 'result.json').write_text(json.dumps({'state': 'PASS', 'source_sha256': hashlib.sha256(source.read_bytes()).hexdigest(),
    'cases': results, 'scope': 'modeled provider and namespace; native statvfs and syscall copy require guest tests'}, indent=2)+'\n')
print('PASS production conversion; fixed-count mutant rejected')
