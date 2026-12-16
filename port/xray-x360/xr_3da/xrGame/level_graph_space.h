////////////////////////////////////////////////////////////////////////////
//	Module 		: level_graph_space.h
//	Created 	: 02.10.2001
//  Modified 	: 08.12.2004
//	Author		: Dmitriy Iassenev
//	Description : Level graph space
////////////////////////////////////////////////////////////////////////////

#pragma once

#ifdef _XBOX
class CLevelGraph;
#endif
namespace LevelGraph {
	class CHeader : private hdrNODES {
#ifdef _XBOX
		friend class ::CLevelGraph;
#endif
	private:
		friend class CRenumbererConverter;

	public:
		ICF	u32				version					() const;
		ICF	u32				vertex_count			() const;
		ICF	float			cell_size				() const;
		ICF	float			factor_y				() const;
		ICF	const Fbox		&box					() const;
		ICF const xrGUID	&guid					() const;
	};

	typedef NodePosition	CPosition;

#ifdef _XBOX
	class __declspec(align(4)) CVertex : private NodeCompressed {
#else
	class CVertex : private NodeCompressed {
#endif
	private:
		friend class CRenumbererConverter;

	public:
		ICF	u32				link					(int i) const;
		ICF	u8				light					() const;
		ICF	u16				cover					(u8 index) const;
		ICF	u16				plane					() const;
		ICF	const CPosition &position				() const;
		ICF	bool			operator<				(const LevelGraph::CVertex &vertex) const;
		ICF	bool			operator>				(const LevelGraph::CVertex &vertex) const;
		ICF	bool			operator==				(const LevelGraph::CVertex &vertex) const;
		friend class CLevelGraph;
	};

	struct SSegment {
		Fvector v1;
		Fvector v2;
	};

	struct SContour : public SSegment {
		Fvector v3;
		Fvector v4;
	};
};
