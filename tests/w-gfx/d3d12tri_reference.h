/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 John Knipper
 *
 * The exact image of d3d12tri: the coverage of VulkanTriangle, corners a quarter
 * pixel off the grid so that no pixel centre lies on an edge. The test checks its
 * readback against it and the AROS controller checks the window. */
#ifndef W_GFX_D3D12TRI_REFERENCE_H
#define W_GFX_D3D12TRI_REFERENCE_H
#define W_GFX_SIZE 64
#ifndef W_GFX_REFERENCE_DIAGONAL
#define W_GFX_REFERENCE_DIAGONAL 63
#endif
/* 0xRRGGBB: red triangle on the clear colour, blue */
static inline unsigned w_gfx_expected_rgb(int x, int y)
{
    return x >= 8 && y >= 8 && x + y <= W_GFX_REFERENCE_DIAGONAL ? 0xff0000u : 0x0000ffu;
}
#endif
