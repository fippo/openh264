;*!
;* \copy
;*     Copyright (c)  2026, Cisco Systems
;*     All rights reserved.
;*
;*     Redistribution and use in source and binary forms, with or without
;*     modification, are permitted provided that the following conditions
;*     are met:
;*
;*        * Redistributions of source code must retain the above copyright
;*          notice, this list of conditions and the following disclaimer.
;*
;*        * Redistributions in binary form must reproduce the above copyright
;*          notice, this list of conditions and the following disclaimer in
;*          the documentation and/or other materials provided with the
;*          distribution.
;*
;*     THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
;*     "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
;*     LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
;*     FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
;*     COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
;*     INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
;*     BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
;*     LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
;*     CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
;*     LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
;*     ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
;*     POSSIBILITY OF SUCH DAMAGE.
;*
;*
;*  psnr.asm
;*
;*  Abstract
;*      avx2 for PSNR routines
;*
;*  History
;*      07/31/2026 Created
;*
;*
;*************************************************************************/
%include "asm_inc.asm"

SECTION .text

;***********************************************************************
; AVX2 functions
;***********************************************************************

%ifdef HAVE_AVX2

;***********************************************************************
;   int64_t WelsCalcSqe_avx2 (const uint8_t* pTar, const int32_t iTarStride,
;                             const uint8_t* pRef, const int32_t iRefStride,
;                             const int32_t iWidth, const int32_t iHeight);
;
;   Sum of the squared differences between the two planes. Only whole 32
;   pixel chunks are summed here, the caller deals with the iWidth & 31
;   columns along the right edge.
;
;   Each 32 bit lane takes two vpmaddwd results per chunk, each of those at
;   most 2 * 255^2, so a row could only wrap once it is wider than
;   32 * 0x7fffffff / (4 * 255 * 255) = 264192 pixels. The accumulator is
;   widened to 64 bit once per row, which keeps that bound out of reach.
;***********************************************************************
WELS_EXTERN WelsCalcSqe_avx2
    %assign push_num 0
    LOAD_6_PARA
    SIGN_EXTENSION r1, r1d
    SIGN_EXTENSION r3, r3d
    SIGN_EXTENSION r4, r4d
    SIGN_EXTENSION r5, r5d
%ifdef X86_32
    push r6
    %assign push_num push_num+1
%endif

    vpxor       xmm0, xmm0, xmm0        ; ymm0: zero
    vpxor       xmm1, xmm1, xmm1        ; ymm1: 64 bit accumulator

    and         r4, -32                 ; iWidth &= -32
    jle         .done                   ; bail if there is not one whole chunk
    test        r5, r5
    jle         .done                   ; bail if iHeight < 1

    ; use end of row pointers so as to enable use of a negative counter as index
    add         r0, r4
    add         r2, r4
    neg         r4

.height_loop:
    vpxor       xmm2, xmm2, xmm2        ; ymm2: 32 bit accumulator, one row
    mov         r6, r4

.width_loop:
    vmovdqu     ymm3, [r0 + r6]
    vmovdqu     ymm4, [r2 + r6]
    vpsubusb    ymm5, ymm3, ymm4
    vpsubusb    ymm4, ymm4, ymm3
    vpor        ymm4, ymm4, ymm5        ; |pTar - pRef| per byte
    vpunpcklbw  ymm3, ymm4, ymm0
    vpunpckhbw  ymm4, ymm4, ymm0
    vpmaddwd    ymm3, ymm3, ymm3
    vpmaddwd    ymm4, ymm4, ymm4
    vpaddd      ymm2, ymm2, ymm3
    vpaddd      ymm2, ymm2, ymm4
    add         r6, 32
    jl          .width_loop

    ; widen the row total to 64 bit before the next row can make it wrap
    vpunpckldq  ymm3, ymm2, ymm0
    vpunpckhdq  ymm4, ymm2, ymm0
    vpaddq      ymm3, ymm3, ymm4
    vpaddq      ymm1, ymm1, ymm3

    add         r0, r1
    add         r2, r3
    sub         r5, 1
    jg          .height_loop

.done:
    vextracti128 xmm2, ymm1, 1
    vpaddq      xmm1, xmm1, xmm2
    vpunpckhqdq xmm2, xmm1, xmm1
    vpaddq      xmm1, xmm1, xmm2
%ifdef X86_32
    vmovd       eax, xmm1
    vpextrd     edx, xmm1, 1
%else
    vmovq       retrq, xmm1
%endif
    vzeroupper

%ifdef X86_32
    pop r6
    %assign push_num push_num-1
%endif
    LOAD_6_PARA_POP
    ret

%endif
