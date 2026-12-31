; SPDX-License-Identifier: GPL-3.0-or-later
; The game's flat panels (layer type 0x11) between the world and the layer on top, in the order the game sent them
; (FIX_ALL_LAYERS). Shared by espelho.ll and espelho_tv.ll: both generators append this file.
; Table (32-bit words, written by espelho.c): 233 how many (0..4); panel i at 256 + 32 * i: 0 the T#; 8 + 8 * eye: crop x, y,
; width, height, then a x, a y, b x, b y (the point m of the world's view falls on a + b * m of the panel); 24 transparency:
; 1 = colour already multiplied by alpha, 2 = plain colour, 3 = opaque.
; mu, mv: the pixel in the world's view (0..1), before the game's curves.

declare <4 x float> @amostra_painel(i32, float, float, ptr addrspace(4))

define <4 x float> @paineis(<4 x float> %mundo, i32 %e, float %mu, float %mv, ptr addrspace(4) %t) alwaysinline {
inicio:
  %pn = getelementptr i32, ptr addrspace(4) %t, i32 233
  %n = load i32, ptr addrspace(4) %pn, align 4
  %tem = icmp ne i32 %n, 0
  br i1 %tem, label %volta, label %fim
volta:
  %i = phi i32 [ 0, %inicio ], [ %i1, %segue ]
  %c = phi <4 x float> [ %mundo, %inicio ], [ %cn, %segue ]
  %i32w = mul i32 %i, 32
  %base = add i32 %i32w, 256
  %pp = getelementptr i32, ptr addrspace(4) %t, i32 %base
  %e8 = mul i32 %e, 8
  %ie = add i32 %e8, 8
  %p0 = getelementptr i32, ptr addrspace(4) %pp, i32 %ie
  %p1 = getelementptr float, ptr addrspace(4) %p0, i32 1
  %p2 = getelementptr float, ptr addrspace(4) %p0, i32 2
  %p3 = getelementptr float, ptr addrspace(4) %p0, i32 3
  %p4 = getelementptr float, ptr addrspace(4) %p0, i32 4
  %p5 = getelementptr float, ptr addrspace(4) %p0, i32 5
  %p6 = getelementptr float, ptr addrspace(4) %p0, i32 6
  %p7 = getelementptr float, ptr addrspace(4) %p0, i32 7
  %rx = load float, ptr addrspace(4) %p0, align 4
  %ry = load float, ptr addrspace(4) %p1, align 4
  %rl = load float, ptr addrspace(4) %p2, align 4
  %ra = load float, ptr addrspace(4) %p3, align 4
  %ax = load float, ptr addrspace(4) %p4, align 4
  %ay = load float, ptr addrspace(4) %p5, align 4
  %bx = load float, ptr addrspace(4) %p6, align 4
  %by = load float, ptr addrspace(4) %p7, align 4
  %mx = fmul float %mu, %bx
  %my = fmul float %mv, %by
  %fx = fadd float %ax, %mx
  %fy = fadd float %ay, %my
  %d1 = fcmp oge float %fx, 0.0
  %d2 = fcmp ole float %fx, 1.0
  %d3 = fcmp oge float %fy, 0.0
  %d4 = fcmp ole float %fy, 1.0
  %d12 = and i1 %d1, %d2
  %d34 = and i1 %d3, %d4
  %dentro = and i1 %d12, %d34
  br i1 %dentro, label %ler, label %segue
ler:
  %tx = fmul float %fx, %rl
  %ty = fmul float %fy, %ra
  %u = fadd float %rx, %tx
  %v = fadd float %ry, %ty
  %s = call <4 x float> @amostra_painel(i32 %i, float %u, float %v, ptr addrspace(4) %t)
  %pm = getelementptr i32, ptr addrspace(4) %pp, i32 24
  %m = load i32, ptr addrspace(4) %pm, align 4
  %alfa0 = extractelement <4 x float> %s, i32 3
  %opaco = icmp eq i32 %m, 3
  %reto = icmp eq i32 %m, 2
  %alfa = select i1 %opaco, float 1.0, float %alfa0
  %fat = select i1 %reto, float %alfa0, float 1.0
  %um = fsub float 1.0, %alfa
  %fv0 = insertelement <4 x float> poison, float %fat, i32 0
  %fv = shufflevector <4 x float> %fv0, <4 x float> poison, <4 x i32> zeroinitializer
  %uv0 = insertelement <4 x float> poison, float %um, i32 0
  %uv = shufflevector <4 x float> %uv0, <4 x float> poison, <4 x i32> zeroinitializer
  %frente = fmul <4 x float> %s, %fv
  %fundo = fmul <4 x float> %c, %uv
  %cm = fadd <4 x float> %frente, %fundo
  br label %segue
segue:
  %cn = phi <4 x float> [ %c, %volta ], [ %cm, %ler ]
  %i1 = add i32 %i, 1
  %mais = icmp ult i32 %i1, %n
  br i1 %mais, label %volta, label %fim
fim:
  %r = phi <4 x float> [ %mundo, %inicio ], [ %cn, %segue ]
  ret <4 x float> %r
}
