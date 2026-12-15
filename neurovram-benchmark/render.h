#pragma once
#include <d3dcompiler.h>
#include <cmath>
#include <algorithm>
static void nv_render(ID3D12Device* d,ID3D12CommandQueue* q,ID3D12CommandAllocator* ca,
 ID3D12GraphicsCommandList* cl,ID3D12Fence* fence,HANDLE event,
 const std::vector<ComPtr<ID3D12Resource>>& textures)
{
 const unsigned n=(unsigned)textures.size(), cols=(unsigned)std::ceil(std::sqrt(double(n)));
 const char* hlsl=R"(
 Texture2D tex:register(t0); SamplerState samp:register(s0);
 cbuffer Params:register(b0){float angle;}
 struct V{float4 pos:SV_Position;float2 uv:TEXCOORD0;};
 V vs(uint id:SV_VertexID){V o;float2 p=float2((id<<1)&2,id&2);o.pos=float4(p*float2(2,-2)+float2(-1,1),0,1);o.uv=p;return o;}
 float4 ps(V i):SV_Target{float2 p=i.uv*2-1;float r=dot(p,p);if(r>0.95)discard;
 float3 normal=float3(p,sqrt(1-r));float2 uv=float2(atan2(normal.x,normal.z)/6.2831853+angle,acos(normal.y)/3.14159265);
 return float4(tex.Sample(samp,uv).rgb*(0.25+0.75*saturate(dot(normal,normalize(float3(-.4,-.5,1))))),1);}
 )";
 ComPtr<ID3DBlob> vs,ps,err,rootblob;
 ck(D3DCompile(hlsl,strlen(hlsl),nullptr,nullptr,nullptr,"vs","vs_5_0",0,0,&vs,&err));err.Reset();
 ck(D3DCompile(hlsl,strlen(hlsl),nullptr,nullptr,nullptr,"ps","ps_5_0",0,0,&ps,&err));
 D3D12_DESCRIPTOR_RANGE range{};range.RangeType=D3D12_DESCRIPTOR_RANGE_TYPE_SRV;range.NumDescriptors=1;
 D3D12_ROOT_PARAMETER params[2]{};params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;params[0].DescriptorTable.NumDescriptorRanges=1;params[0].DescriptorTable.pDescriptorRanges=&range;params[0].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
 params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;params[1].Constants.Num32BitValues=1;params[1].ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
 D3D12_STATIC_SAMPLER_DESC sampler{};sampler.Filter=D3D12_FILTER_MIN_MAG_MIP_LINEAR;sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D12_TEXTURE_ADDRESS_MODE_WRAP;sampler.MaxLOD=D3D12_FLOAT32_MAX;sampler.MaxAnisotropy=1;sampler.ComparisonFunc=D3D12_COMPARISON_FUNC_ALWAYS;sampler.ShaderVisibility=D3D12_SHADER_VISIBILITY_PIXEL;
 D3D12_ROOT_SIGNATURE_DESC rs{};rs.NumParameters=2;rs.pParameters=params;rs.NumStaticSamplers=1;rs.pStaticSamplers=&sampler;
 err.Reset();ck(D3D12SerializeRootSignature(&rs,D3D_ROOT_SIGNATURE_VERSION_1,&rootblob,&err));
 ComPtr<ID3D12RootSignature> root;ck(d->CreateRootSignature(0,rootblob->GetBufferPointer(),rootblob->GetBufferSize(),IID_PPV_ARGS(&root)));
 D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};pd.pRootSignature=root.Get();pd.VS={vs->GetBufferPointer(),vs->GetBufferSize()};pd.PS={ps->GetBufferPointer(),ps->GetBufferSize()};
 pd.RasterizerState.FillMode=D3D12_FILL_MODE_SOLID;pd.RasterizerState.CullMode=D3D12_CULL_MODE_NONE;pd.RasterizerState.DepthClipEnable=TRUE;
 auto& blend=pd.BlendState.RenderTarget[0];blend.SrcBlend=D3D12_BLEND_ONE;blend.DestBlend=D3D12_BLEND_ZERO;blend.BlendOp=D3D12_BLEND_OP_ADD;blend.SrcBlendAlpha=D3D12_BLEND_ONE;blend.DestBlendAlpha=D3D12_BLEND_ZERO;blend.BlendOpAlpha=D3D12_BLEND_OP_ADD;blend.LogicOp=D3D12_LOGIC_OP_NOOP;blend.RenderTargetWriteMask=15;
 pd.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_ALWAYS;pd.DepthStencilState.FrontFace={D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,D3D12_STENCIL_OP_KEEP,D3D12_COMPARISON_FUNC_ALWAYS};pd.DepthStencilState.BackFace=pd.DepthStencilState.FrontFace;
 pd.SampleMask=~0u;pd.PrimitiveTopologyType=D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;pd.NumRenderTargets=1;pd.RTVFormats[0]=DXGI_FORMAT_R8G8B8A8_UNORM;pd.SampleDesc.Count=1;
 ComPtr<ID3D12PipelineState> pso;ck(d->CreateGraphicsPipelineState(&pd,IID_PPV_ARGS(&pso)));
 D3D12_DESCRIPTOR_HEAP_DESC hd{};hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;hd.NumDescriptors=n;hd.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
 ComPtr<ID3D12DescriptorHeap> srv,rtv;ck(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&srv)));hd.Type=D3D12_DESCRIPTOR_HEAP_TYPE_RTV;hd.NumDescriptors=1;hd.Flags=D3D12_DESCRIPTOR_HEAP_FLAG_NONE;ck(d->CreateDescriptorHeap(&hd,IID_PPV_ARGS(&rtv)));
 auto cpu=srv->GetCPUDescriptorHandleForHeapStart();auto gpu=srv->GetGPUDescriptorHandleForHeapStart();unsigned stride=d->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
 for(unsigned i=0;i<n;++i){d->CreateShaderResourceView(textures[i].Get(),nullptr,cpu);cpu.ptr+=stride;}
 D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;hp.CreationNodeMask=hp.VisibleNodeMask=1;
 D3D12_RESOURCE_DESC rd{};rd.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;rd.Width=1920;rd.Height=1080;rd.DepthOrArraySize=1;rd.MipLevels=1;rd.Format=DXGI_FORMAT_R8G8B8A8_UNORM;rd.SampleDesc.Count=1;rd.Flags=D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
 ComPtr<ID3D12Resource> target;ck(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,D3D12_RESOURCE_STATE_RENDER_TARGET,nullptr,IID_PPV_ARGS(&target)));
 auto rt=rtv->GetCPUDescriptorHandleForHeapStart();d->CreateRenderTargetView(target.Get(),nullptr,rt);
 std::vector<double> times;
 for(unsigned frame=0;frame<330;++frame){
 auto start=std::chrono::steady_clock::now();ck(ca->Reset());ck(cl->Reset(ca,pso.Get()));cl->SetGraphicsRootSignature(root.Get());ID3D12DescriptorHeap* heaps[]={srv.Get()};cl->SetDescriptorHeaps(1,heaps);cl->OMSetRenderTargets(1,&rt,FALSE,nullptr);float clear[]={.1f,.15f,.2f,1};cl->ClearRenderTargetView(rt,clear,0,nullptr);cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
 float angle=frame*.005f;cl->SetGraphicsRoot32BitConstants(1,1,&angle,0);
 for(unsigned i=0;i<n;++i){float x=float(i%cols)*1920/cols,y=float(i/cols)*1080/cols;D3D12_VIEWPORT vp{x,y,1920.f/cols,1080.f/cols,0,1};D3D12_RECT sc{0,0,1920,1080};cl->RSSetViewports(1,&vp);cl->RSSetScissorRects(1,&sc);auto handle=gpu;handle.ptr+=UINT64(i)*stride;cl->SetGraphicsRootDescriptorTable(0,handle);cl->DrawInstanced(3,1,0,0);}
 ck(cl->Close());ID3D12CommandList* lists[]={cl};q->ExecuteCommandLists(1,lists);UINT64 value=1024+frame;ck(q->Signal(fence,value));ck(fence->SetEventOnCompletion(value,event));if(WaitForSingleObject(event,INFINITE)!=WAIT_OBJECT_0)exit(6);
 if(frame>=30)times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count());
 }
 double sum=0;for(double t:times)sum+=t;std::sort(times.begin(),times.end());printf("render_fps=%.3f frame_ms=%.3f p99_ms=%.3f\n",1000*times.size()/sum,sum/times.size(),times[(times.size()*99+99)/100-1]);
}
