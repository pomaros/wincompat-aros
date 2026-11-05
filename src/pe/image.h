/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper */
#ifndef WCON_PE_IMAGE_H
#define WCON_PE_IMAGE_H
#include <stddef.h>
#include <stdint.h>
/* Bootstrap validation only. No execution, OS mappings or Windows API stubs. */
struct wcon_pe {
    const unsigned char *file;
    size_t file_size;
    uint64_t preferred_base;
    uint32_t image_size, headers_size, entry, section_offset;
    uint16_t sections, machine; /* machine is CHPE-classified, not the raw COFF tag */
    uint16_t mapped_view; /* query-only descriptor; never rematerialize its raw file */
    uint32_t directories[16][2];
};
enum wcon_pe_error { WCON_PE_OK, WCON_PE_FORMAT, WCON_PE_RANGE,
    WCON_PE_ARCH, WCON_PE_RELOCATION, WCON_PE_OVERLAP, WCON_PE_NOT_FOUND, WCON_PE_CAPACITY };
/* Output is unchanged on failure. Files remain caller-owned and immutable. */
int wcon_pe_open(const void *, size_t, struct wcon_pe *);
enum wcon_pe_machine { WCON_PE_I386=0x014c, WCON_PE_ARM64=0xaa64, WCON_PE_AMD64=0x8664,
    WCON_PE_ARM64EC=0xa641, WCON_PE_ARM64X=0xa64e };
/* Explicit image inspection/admission. The ordinary bootstrap stays ARM64-only. */
int wcon_pe_open_machine(const void *,size_t,uint16_t,struct wcon_pe *);
/* Unrelocated ARM64EC projection of an ARM64X image, in unpublished scratch
 * storage. Applies supported v1 ARM64X dynamic fixups, not base relocations.
 * On failure discard storage. This does not establish executable readiness. */
int wcon_pe_copy_arm64ec_image(const struct wcon_pe *,void *,size_t);
/* Describe an already relocated projected image for mapped export/import
 * queries. Raw file/section ownership stays with the original descriptor.
 * Output unchanged on failure; copy/materialize refuse query-only views. */
int wcon_pe_arm64ec_view(const struct wcon_pe *,const void *,size_t,uint64_t,struct wcon_pe *);
struct wcon_pe_ec_metadata {
    uint32_t version,code_map,code_map_count,redirections,redirection_count;
    uint32_t auxiliary_iat,auxiliary_iat_copy;
};
int wcon_pe_arm64ec_metadata(const struct wcon_pe *,const void *,size_t,uint64_t,
    struct wcon_pe_ec_metadata *);
/* Map an exported RVA to its native EC entry when a redirection exists.
 * Ordinary import IAT values must retain their x64-compatible export RVAs. */
int wcon_pe_arm64ec_redirect(const struct wcon_pe *,const void *,size_t,uint64_t,
    uint32_t,uint32_t *);
/* Project, validate mapped headers and apply the projected DIR64 relocation
 * table at base. Scratch must be separate from image/file; needed receives its
 * required byte count (CAPACITY permits a sized retry). Discard image on error.
 * No executable mapping, imports, bitmap or process state is established. */
int wcon_pe_materialize_arm64ec(const struct wcon_pe *,void *,size_t,uint64_t,
    void *,size_t,size_t *needed);
/* Copy headers/sections without relocation. Wine's process loader owns main
 * image relocations; the bootstrap must not pre-apply that delta. */
int wcon_pe_copy_image(const struct wcon_pe *,void *,size_t);
/* Caller supplies separate fresh writable storage >= image_size. On failure
 * discard it; never publish executable mappings before all fixups succeed. */
int wcon_pe_materialize(const struct wcon_pe *, void *, size_t, uint64_t);
struct wcon_pe_export { uint32_t rva; const char *forwarder; };
/* Forwarder points into caller-owned mapped storage; it must be resolved as a
 * module/symbol, never called as code. Output unchanged on failure. */
int wcon_pe_find_export(const struct wcon_pe *, const void *, size_t,
    const char *, struct wcon_pe_export *);
int wcon_pe_find_ordinal(const struct wcon_pe *, const void *, size_t,
    uint32_t, struct wcon_pe_export *);
struct wcon_pe_module {
    const char *name;
    const struct wcon_pe *pe;
    unsigned char *image;
    size_t capacity;
    uint64_t base;
};
/* Build a dense Windows EC bitmap: one bit per 4KiB virtual page, bit1 only
 * for CHPE code-map kind1. Unmarked x64/native/padding pages stay zero.
 * address_limit is exclusive/page aligned. Validate all inputs before writing;
 * needed permits a sized retry. Inputs and output must be independently owned. */
int wcon_pe_arm64ec_bitmap(const struct wcon_pe_module *,size_t,uint64_t,
    void *,size_t,size_t *needed);
struct wcon_pe_fixup { size_t module; uint32_t rva; uint64_t value; };
/* Caller owns an unpublished graph and scratch space. Resolve every eager
 * import before writing any IAT slot. Failure leaves images and used unchanged;
 * scratch is unspecified. Delay imports require separate runtime support. */
int wcon_pe_bind_imports(const struct wcon_pe_module *, size_t,
    struct wcon_pe_fixup *, size_t, size_t *);
#endif
