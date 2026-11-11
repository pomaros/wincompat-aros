#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Check production keyboard translation with explicit native keymap results."""
import argparse, hashlib, json, subprocess
from pathlib import Path
root = Path(__file__).resolve().parents[2]
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--out', type=Path, required=True)
out = p.parse_args().out.resolve()
out.mkdir(exist_ok=False)
source = (root / 'src/linux/display.c').read_text()
actual = source[source.index('static const uint16_t rawkey_map[128]'):
                source.index('/* Called from the service loop:')]
prefix = r'''
#include <stdint.h>
#include <stddef.h>
#include <assert.h>
#include <stdio.h>
typedef unsigned char UBYTE; typedef unsigned short UWORD;
typedef int32_t LONG; typedef char *STRPTR; typedef const unsigned char *CONST_STRPTR;
typedef void *APTR;
#define IEQUALIFIER_CONTROL 8
#define IEQUALIFIER_LCOMMAND 16
#define IEQUALIFIER_RCOMMAND 32
#define IECLASS_RAWKEY 1
#define KCF_DEAD 64
struct IntuiMessage { unsigned Qualifier; void *IAddress; };
struct InputEvent { unsigned ie_Class,ie_Code,ie_Qualifier; void *ie_EventAddress; };
struct KeyMap { const UBYTE *km_LoKeyMapTypes,*km_HiKeyMapTypes; };
static UBYTE low[64],high[64];
static struct KeyMap map={low,high};
static void *KeymapBase=(void *)1;
static LONG mapped=1;
static UBYTE character='a';
static struct KeyMap *AskKeyMapDefault(void) { return &map; }
static void *OpenLibrary(CONST_STRPTR name,int version) { (void)name;(void)version;return NULL; }
static LONG MapRawKey(struct InputEvent *event,STRPTR text,size_t size,void *custom) {
    assert(event->ie_Class==IECLASS_RAWKEY && size>=1 && !custom);
    text[0]=(event->ie_Qualifier&IEQUALIFIER_CONTROL)?1:character;
    return mapped;
}
'''
suffix = r'''
int main(void) {
    struct IntuiMessage m={0};
    assert((key_code(&m,0x10)&0xffff)=='A');
    m.Qualifier=IEQUALIFIER_CONTROL;
    assert((key_code(&m,0x10)&0xffff)=='A');
    m.Qualifier=IEQUALIFIER_LCOMMAND;
    assert((key_code(&m,0x10)&0xffff)=='A');
    m.Qualifier=0; mapped=0;low[0x1a]=KCF_DEAD;
    assert(key_code(&m,0x1a)==0);
    assert((key_code(&m,0x60)&0xffff)==0xa0); /* Shift is not a dead key. */
    mapped=1; character=249;
    assert(key_code(&m,0x2a)==(0xe7u|(249u<<16)));
    m.Qualifier=IEQUALIFIER_CONTROL;
    assert((key_code(&m,0x2a)&0xffff)==0xde); /* Nonletter shortcut stays positional. */
    m.Qualifier=0;mapped=-1;assert((key_code(&m,0x10)&0xffff)=='Q');
    mapped=2;assert((key_code(&m,0x10)&0xffff)=='Q');
    KeymapBase=NULL;assert((key_code(&m,0x10)&0xffff)=='Q');
    puts("KEYMAP HOST_PASS letter_shortcuts dead_suppression modifier_fallback latin1_packet errors");
    return 0;
}
'''
variants = {'actual': actual,
            'dead-prefix': actual.replace('if (types && (types[code & 63] & KCF_DEAD)) return 0;', '(void)types;'),
            'control-character': actual.replace('m->Qualifier & (shortcut ? ~IEQUALIFIER_CONTROL : ~0u)', 'm->Qualifier')}
results = {}
for name, code in variants.items():
    assert name == 'actual' or code != actual
    path = out / name
    path.mkdir()
    (path / 'test.c').write_text(prefix + code + suffix)
    subprocess.run(['clang','-O1','-g','-Wall','-Wextra','-Werror','-Wno-unused-variable',
                    '-fsanitize=address,undefined',str(path/'test.c'),'-o',str(path/'test')],check=True)
    run = subprocess.run([str(path/'test')],capture_output=True,text=True,timeout=10)
    (path/'output.txt').write_text(run.stdout+run.stderr)
    assert (run.returncode==0)==(name=='actual'),(name,run.stderr)
    if name!='actual': assert 'key_code' in run.stderr
    results[name]=run.returncode
(out/'result.json').write_text(json.dumps({'state':'HOST_PASS','scope':'production translation with modeled keymap; not native keyboard delivery',
    'source_sha256':hashlib.sha256(source.encode()).hexdigest(),'returncodes':results},indent=2)+'\n')
print((out/'actual/output.txt').read_text(),end='')
