// Shared original pass-state bodies. Included by the Windows recorder and
// by the narrow Xbox translation unit so both paths use the same semantics.
void CBlender_Compile::PassSET_ZB(BOOL bZTest, BOOL bZWrite, BOOL bInvertZTest)
{
    if (Pass()) bZWrite = FALSE;
    RS.SetRS(D3DRS_ZFUNC,
        bZTest ? (bInvertZTest ? D3DCMP_GREATER : D3DCMP_LESSEQUAL) : D3DCMP_ALWAYS);
    RS.SetRS(D3DRS_ZWRITEENABLE, BC(bZWrite));
}

void CBlender_Compile::PassSET_ablend_mode(BOOL bABlend, u32 abSRC, u32 abDST)
{
    if (bABlend && D3DBLEND_ONE == abSRC && D3DBLEND_ZERO == abDST)
        bABlend = FALSE;
    RS.SetRS(D3DRS_ALPHABLENDENABLE, BC(bABlend));
    RS.SetRS(D3DRS_SRCBLEND, bABlend ? abSRC : D3DBLEND_ONE);
    RS.SetRS(D3DRS_DESTBLEND, bABlend ? abDST : D3DBLEND_ZERO);
}

void CBlender_Compile::PassSET_ablend_aref(BOOL bATest, u32 aRef)
{
    clamp(aRef, 0u, 255u);
    RS.SetRS(D3DRS_ALPHATESTENABLE, BC(bATest));
    if (bATest) RS.SetRS(D3DRS_ALPHAREF, u32(aRef));
}

void CBlender_Compile::PassSET_Blend(BOOL bABlend, u32 abSRC, u32 abDST,
    BOOL bATest, u32 aRef)
{
    PassSET_ablend_mode(bABlend, abSRC, abDST);
#ifdef DEBUG
    if (strstr(Core.Params, "-noaref")) { bATest = FALSE; aRef = 0; }
#endif
    PassSET_ablend_aref(bATest, aRef);
}

void CBlender_Compile::PassSET_LightFog(BOOL bLight, BOOL bFog)
{
#ifdef _XBOX
    R_ASSERT2(!bLight && !bFog,
        "Xbox R1 fixed-function lighting/fog needs shader mapping");
#else
    RS.SetRS(D3DRS_LIGHTING, BC(bLight));
    RS.SetRS(D3DRS_FOGENABLE, BC(bFog));
#endif
}
