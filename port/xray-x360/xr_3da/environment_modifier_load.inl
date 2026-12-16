void	CEnvModifier::load	(IReader* fs)
{
#ifdef _XBOX
	xr_environment_modifier_input::record value;
	const char* error=xr_environment_modifier_input::read(*fs,value);
	R_ASSERT3(!error,"Invalid environment modifier record",error);
	memcpy(&position,&value.fields[0],12);
	memcpy(&radius,&value.fields[3],4);memcpy(&power,&value.fields[4],4);
	memcpy(&far_plane,&value.fields[5],4);memcpy(&fog_color,&value.fields[6],12);
	memcpy(&fog_density,&value.fields[9],4);memcpy(&ambient,&value.fields[10],12);
	memcpy(&sky_color,&value.fields[13],12);memcpy(&hemi_color,&value.fields[16],12);
#else
//	Fvector			dummy;
	fs->r_fvector3	(position);
	radius			= fs->r_float	();
	power			= fs->r_float	();
	far_plane		= fs->r_float	();
	fs->r_fvector3	(fog_color);
	fog_density		= fs->r_float	();
	fs->r_fvector3	(ambient);
	fs->r_fvector3	(sky_color);
	fs->r_fvector3	(hemi_color);
#endif
}
