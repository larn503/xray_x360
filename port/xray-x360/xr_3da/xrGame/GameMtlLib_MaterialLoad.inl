void SGameMtl::Load(IReader& fs)
{
	R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_MAIN));
	ID						= gamemtl_read_u32(fs);
    fs.r_stringZ			(m_Name);

    if (fs.find_chunk(GAMEMTL_CHUNK_DESC)){
		fs.r_stringZ		(m_Desc);
    }
    
	R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_FLAGS));
    Flags.assign			(gamemtl_read_u32(fs));

	R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_PHYSICS));
    fPHFriction				= gamemtl_read_float(fs);
    fPHDamping				= gamemtl_read_float(fs);
    fPHSpring				= gamemtl_read_float(fs);
    fPHBounceStartVelocity 	= gamemtl_read_float(fs);
    fPHBouncing				= gamemtl_read_float(fs);

	R_ASSERT(fs.find_chunk(GAMEMTL_CHUNK_FACTORS));
    fShootFactor			= gamemtl_read_float(fs);
    fBounceDamageFactor		= gamemtl_read_float(fs);
    fVisTransparencyFactor	= gamemtl_read_float(fs);
    fSndOcclusionFactor		= gamemtl_read_float(fs);

	if(fs.find_chunk(GAMEMTL_CHUNK_FLOTATION))
	    fFlotationFactor	= gamemtl_read_float(fs);

    if(fs.find_chunk(GAMEMTL_CHUNK_INJURIOUS))
	    fInjuriousSpeed		= gamemtl_read_float(fs);
}

