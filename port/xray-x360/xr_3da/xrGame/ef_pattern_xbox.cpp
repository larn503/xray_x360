#include "stdafx.h"
#include "ef_pattern.h"
#include "ef_storage.h"
#include "ef_reader_xbox.h"

#ifdef _XBOX
bool CPatternFunction::validate_native(IReader& reader,LPCSTR& error){
    XrEvaluation::View view;return XrEvaluation::validate(reader,view,error);
}
void CPatternFunction::load_native(LPCSTR name){
    if(!m_storage||!name||!name[0]||!xr_FS||!FS.m_Flags.is(CLocatorAPI::flReady)||!FS.path_exist("$game_ai$")){
        Debug.fatal(DEBUG_INFO,"Evaluation function requires real storage, ready FS/AI alias and name");abort();
    }
    if(m_tpPatterns||m_dwaAtomicFeatureRange||m_dwaVariableTypes||m_faParameters||m_dwaVariableValues||m_dwaPatternIndexes){
        Debug.fatal(DEBUG_INFO,"Evaluation function reload is unsupported: %s",name);abort();
    }
    IReader* reader=FS.r_open("$game_ai$",name);XrEvaluation::View view;LPCSTR error="efd_file_missing";
    if(!reader||!XrEvaluation::validate(*reader,view,error)){
        if(reader)FS.r_close(reader);Debug.fatal(DEBUG_INFO,"Evaluation function %s: %s",name,error);abort();
    }
    if(ef_storage().m_fpaBaseFunctions[view.function_type]){
        FS.r_close(reader);Debug.fatal(DEBUG_INFO,"Evaluation function slot already registered: %s",name);abort();
    }
    m_tEFHeader.dwBuilderVersion=XrEvaluation::word(view.data);m_tEFHeader.dwDataFormat=XrEvaluation::word(view.data+4);
    m_dwVariableCount=view.variables;m_dwFunctionType=view.function_type;m_dwPatternCount=view.pattern_count;m_dwParameterCount=view.parameter_count;
    m_fMinResultValue=view.minimum;m_fMaxResultValue=view.maximum;
    m_dwaAtomicFeatureRange=xr_alloc<u32>(m_dwVariableCount);m_dwaVariableTypes=xr_alloc<u32>(m_dwVariableCount);m_dwaVariableValues=xr_alloc<u32>(m_dwVariableCount);
    for(u32 i=0;i<m_dwVariableCount;++i){m_dwaAtomicFeatureRange[i]=XrEvaluation::word(view.ranges+4*i);m_dwaVariableTypes[i]=XrEvaluation::word(view.types+4*i);}
    m_tpPatterns=xr_alloc<SPattern>(m_dwPatternCount);m_dwaPatternIndexes=xr_alloc<u32>(m_dwPatternCount);
    const u8* pattern=view.patterns;u32 total=0;
    for(u32 i=0;i<m_dwPatternCount;++i){
        SPattern& target=m_tpPatterns[i];target.dwCardinality=XrEvaluation::word(pattern);pattern+=4;
        target.dwaVariableIndexes=xr_alloc<u32>(target.dwCardinality);m_dwaPatternIndexes[i]=total;u32 product=1;
        for(u32 j=0;j<target.dwCardinality;++j){const u32 index=XrEvaluation::word(pattern);pattern+=4;target.dwaVariableIndexes[j]=index;product*=m_dwaAtomicFeatureRange[index];}
        total+=product;
    }
    m_faParameters=xr_alloc<float>(m_dwParameterCount);
    for(u32 i=0;i<m_dwParameterCount;++i)m_faParameters[i]=XrEvaluation::real(view.parameters+4*i);
    FS.r_close(reader);
    string_path path;FS.update_path(path,"$game_ai$",name);_splitpath(path,0,0,m_caName,0);
    // Publish only fully validated, materialized real pattern functions.
    ef_storage().m_fpaBaseFunctions[m_dwFunctionType]=this;
}
#endif
