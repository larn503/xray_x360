#pragma once

namespace xr_texture_format {
enum kind { regular, ogm, avi, sequence };
// Call with the genuine FS and the already normalized resource name.
template<class filesystem_type,unsigned N>
inline kind discover(filesystem_type& filesystem,const char* name,char (&resolved)[N])
{
    if(filesystem.exist(resolved,"$game_textures$",name,".ogm"))return ogm;
    if(filesystem.exist(resolved,"$game_textures$",name,".avi"))return avi;
    if(filesystem.exist(resolved,"$game_textures$",name,".seq"))return sequence;
    resolved[0]=0;return regular;
}
}
