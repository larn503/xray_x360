// Host-only XDK compiler API control. Reads original HLSL; no renderer substitute.
#include <windows.h>
#include <d3dx9.h>
#include <stdio.h>

int main(int argc,char** argv)
{
    if(argc!=2)return 2;
    unsigned failed=0;
    for(unsigned compact=0;compact<2;++compact){
        D3DXSHADER_COMPILE_PARAMETERSA parameters;
        ZeroMemory(&parameters,sizeof(parameters));
        parameters.Flags=compact?D3DXSHADEREX_REMOVE_UNUSED_PS_INPUTS:0;
        ID3DXBuffer* code=NULL;ID3DXBuffer* errors=NULL;
        ID3DXConstantTable* constants=NULL;
        const HRESULT hr=D3DXCompileShaderFromFileExA(argv[1],NULL,NULL,
            "main_ps_1_1","ps_1_1",D3DXSHADER_DEBUG|D3DXSHADER_PACKMATRIX_ROWMAJOR,
            &code,&errors,&constants,&parameters);
        printf("COMPILE compact=%u hr=%08x bytes=%u\n",compact,unsigned(hr),code?unsigned(code->GetBufferSize()):0);
        if(errors)printf("%s\n",static_cast<const char*>(errors->GetBufferPointer()));
        if(SUCCEEDED(hr)&&code){
            ID3DXBuffer* listing=NULL;
            const HRESULT disasm=D3DXDisassembleShader(static_cast<const DWORD*>(code->GetBufferPointer()),FALSE,NULL,&listing);
            printf("DISASSEMBLY compact=%u hr=%08x\n",compact,unsigned(disasm));
            if(listing){printf("%s\n",static_cast<const char*>(listing->GetBufferPointer()));listing->Release();}
            if(FAILED(disasm))++failed;
        }else ++failed;
        if(code)code->Release();if(errors)errors->Release();if(constants)constants->Release();
        if(parameters.pUPDBBuffer)parameters.pUPDBBuffer->Release();
    }
    return failed?1:0;
}
