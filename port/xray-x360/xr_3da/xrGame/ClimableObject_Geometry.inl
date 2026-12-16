float		CClimableObject::	DDLowerP		(CPHCharacter	*actor,Fvector	&out_dir)const
{
	VERIFY(actor);
	Fvector pos;
	LowerPoint(out_dir);
	actor->GetFootCenter(pos);
	out_dir.sub(pos);
	return to_mag_and_dir(out_dir);
}
float		CClimableObject::	DDUpperP		(CPHCharacter	*actor,Fvector	&out_dir)const
{
	VERIFY(actor);
	Fvector pos;
	UpperPoint(out_dir);
	actor->GetFootCenter(pos);
	out_dir.sub(pos);
	return to_mag_and_dir(out_dir);
}


void		CClimableObject::	DefineClimbState	(CPHCharacter	*actor)const
{


}
float		CClimableObject::DDAxis(Fvector& dir)const
{
	dir.set(m_axis);
	return to_mag_and_dir(dir);
}

float	CClimableObject::DDSide(Fvector& dir)const
{
	dir.set(m_side);
	return to_mag_and_dir(dir);
}
float	CClimableObject::DDNorm(Fvector &dir)const
{
	dir.set(m_norm);
	return to_mag_and_dir(dir);
}
float		CClimableObject::	DDToAxis			(CPHCharacter	*actor,Fvector &out_dir)const
{
	VERIFY(actor);
	DToAxis(actor,out_dir);
	return to_mag_and_dir(out_dir);
}

void	CClimableObject::	POnAxis	(CPHCharacter	*actor,Fvector	&P)const
{
	VERIFY(actor);
	actor->GetFootCenter(P);
	prg_pos_on_axis(Position(),m_axis,P);
}
void		CClimableObject::	LowerPoint			(Fvector &P)const
{
	P.sub(XFORM().c,m_axis);
	P.add(m_norm);
}

void		CClimableObject::	UpperPoint			(Fvector &P)const
{
	P.add(XFORM().c,m_axis);
	P.add(m_norm);
}

void		CClimableObject::DToAxis(CPHCharacter *actor,Fvector &dir)const
{
	VERIFY(actor);
	POnAxis(actor,dir);
	Fvector pos;actor->GetFootCenter(pos);
	dir.sub(pos);
}
void CClimableObject::DSideToAxis		(CPHCharacter	*actor,Fvector	&dir)const
{
	VERIFY(actor);
	DToAxis(actor,dir);
	Fvector side;side.set(m_side);
	to_mag_and_dir(side);
	side.mul(side.dotproduct(dir));
	dir.set(side);
}

float CClimableObject::DDSideToAxis(CPHCharacter *actor,Fvector &dir)const
{
	VERIFY(actor);
	DToAxis(actor,dir);
	Fvector side;side.set(m_side);to_mag_and_dir(side);
	float dot=side.dotproduct(dir);
	if(dot>0.f)
	{
		dir.set(side);
		return dot;
	}
	else
	{
		dir.set(side);
		dir.invert();
		return -dot;
	}
	
}

void CClimableObject::DToPlain(CPHCharacter *actor,Fvector &dist)const
{
 VERIFY(actor);
 DToAxis(actor,dist);
 Fvector norm;norm.set(m_norm);
 to_mag_and_dir(norm);
 float dot=norm.dotproduct(dist);
 norm.mul(dot);
 dist.set(norm);
}

float CClimableObject::DDToPlain(CPHCharacter *actor,Fvector &dir)const
{
	VERIFY(actor);
	DToPlain(actor,dir);
	return to_mag_and_dir(dir);
}

bool CClimableObject::InTouch(CPHCharacter *actor)const
{
	VERIFY(actor);
	Fvector dir;
	const float normal_tolerance=0.05f;
	float foot_radius=actor->FootRadius();
	return (DDToPlain(actor,dir)<foot_radius+m_norm.magnitude()+normal_tolerance&&
			DDSideToAxis(actor,dir)<m_side.magnitude())&&InRange(actor);
	
}

float CClimableObject::AxDistToUpperP(CPHCharacter *actor)const
{
	VERIFY(actor);
	Fvector v1,v2;
	actor->GetFootCenter(v1);
	UpperPoint(v2);
	v2.sub(v1);
	v1.set(m_axis);to_mag_and_dir(v1);
	return v1.dotproduct(v2);
}

float CClimableObject::AxDistToLowerP(CPHCharacter *actor)const
{
	VERIFY(actor);
	Fvector v1,v2;
	actor->GetFootCenter(v1);
	LowerPoint(v2);
	v2.sub(v1);
	v1.set(m_axis);to_mag_and_dir(v1);
	return -v1.dotproduct(v2);
}
bool CClimableObject::InRange(CPHCharacter *actor)const
{
	VERIFY(actor);
	return AxDistToLowerP(actor)>-down_leader_extension_tolerance && AxDistToUpperP(actor)+actor->FootRadius()>-up_leader_extension_tolerance;
}


bool CClimableObject::BeforeLadder(CPHCharacter *actor,float tolerance/*=0.f*/)const
{
	VERIFY(actor);
	Fvector d;
	DToAxis(actor,d);
	Fvector n;n.set(Norm());
	float width=to_mag_and_dir(n);
	return d.dotproduct(n)<-(width+actor->FootRadius()/2.f+tolerance);
}

