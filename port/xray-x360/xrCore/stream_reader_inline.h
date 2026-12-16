#ifndef STREAM_READER_INLINE_H
#define STREAM_READER_INLINE_H

IC	CStreamReader::CStreamReader						()
{
#ifdef _XBOX
	m_file_mapping_handle = INVALID_HANDLE_VALUE;
	m_current_map_view_of_file = m_start_pointer = m_current_pointer = 0;
	m_current_offset_from_start = m_current_window_size = 0;
	m_xbox_path[0] = 0;
#endif
}

IC	CStreamReader::CStreamReader						(const CStreamReader &object) :
	m_start_offset	(object.m_start_offset),
	m_file_size		(object.m_file_size),
	m_archive_size	(object.m_archive_size),
	m_window_size	(object.m_window_size)
{
	// should be never called
}

IC	CStreamReader &CStreamReader::operator=				(const CStreamReader &)
{
	// should be never called
	return			(*this);
}

IC	const HANDLE &CStreamReader::file_mapping_handle	() const
{
	return			(m_file_mapping_handle);
}

IC	void CStreamReader::unmap							()
{
#ifdef _XBOX
	xr_free(m_current_map_view_of_file);
	m_current_map_view_of_file = m_start_pointer = m_current_pointer = 0;
#else
	UnmapViewOfFile	(m_current_map_view_of_file);
#endif
}

IC	void CStreamReader::remap							(const u32 &new_offset)
{
#ifndef _XBOX
	unmap			();
#endif
	map				(new_offset);
}

IC	u32 CStreamReader::elapsed							()	const
{
	u32				offset_from_file_start = tell();
	VERIFY			(m_file_size >= offset_from_file_start);
	return			(m_file_size - offset_from_file_start);
}

IC	const u32 &CStreamReader::length					() const
{
	return			(m_file_size);
}

IC	void CStreamReader::seek							(const int &offset)
{
	advance			(offset - tell());
}

IC	u32 CStreamReader::tell								() const
{
	VERIFY			(m_current_pointer >= m_start_pointer);
	VERIFY			(u32(m_current_pointer - m_start_pointer) <= m_current_window_size);
	return			(m_current_offset_from_start + (m_current_pointer - m_start_pointer));
}

IC	void CStreamReader::close							()
{
	destroy			();
	CStreamReader	*self = this;
	xr_delete		(self);
}

#endif // STREAM_READER_INLINE_H
