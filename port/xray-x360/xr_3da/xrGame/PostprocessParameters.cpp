#include "stdafx.h"
#include "postprocessanimator.h"
#ifdef _XBOX
#include "postprocess_input.h"
#endif

// postprocess value LOAD method implementation
void CPostProcessValue::load (IReader &pReader)
{
    m_Value.Load_2 (pReader);
}

void CPostProcessValue::save (IWriter &pWriter)
{
    m_Value.Save (pWriter);
}
 
// postprocess color LOAD method implementation
void CPostProcessColor::load (IReader &pReader)
{
#ifdef _XBOX
    xr_postprocess_input::info checked;
    const char* error=xr_postprocess_input::validate(pReader,checked,true);
    R_ASSERT3(!error,"Invalid postprocess color",error);
    u32 bits=xr_read_le32(static_cast<const u8*>(pReader.pointer()));
    memcpy(&m_fBase,&bits,4);pReader.advance(4);
    m_Red.Load_2(pReader);m_Green.Load_2(pReader);m_Blue.Load_2(pReader);
#else
    m_fBase = pReader.r_float	();
    m_Red.Load_2				(pReader);
    m_Green.Load_2				(pReader);
    m_Blue.Load_2				(pReader);
#endif
}

void CPostProcessColor::save (IWriter &pWriter)
{
    pWriter.w_float				(m_fBase);
    m_Red.Save					(pWriter);
    m_Green.Save				(pWriter);
    m_Blue.Save					(pWriter);
}

