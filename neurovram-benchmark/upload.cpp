#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <chrono>
#include <array>
#include <string>
#include "../libs/vkd3d/neurovram_texture.h"
using Microsoft::WRL::ComPtr;
static void ck(HRESULT h){if(FAILED(h)){fprintf(stderr,"HRESULT %08lx\n",(unsigned long)h);exit(1);}}
#include "render.h"
int main(int argc,char**argv){
 unsigned n=argc>1?atoi(argv[1]):128,mode=argc>2?atoi(argv[2]):0;
 if(!n||n>512||mode>3)return 2;
 ComPtr<IDXGIFactory4> f;ck(CreateDXGIFactory1(IID_PPV_ARGS(&f)));
 ComPtr<IDXGIAdapter1> a;ComPtr<ID3D12Device> d;
 for(UINT i=0;f->EnumAdapters1(i,&a)!=DXGI_ERROR_NOT_FOUND;++i){DXGI_ADAPTER_DESC1 ad{};ck(a->GetDesc1(&ad));if(!(ad.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)&&SUCCEEDED(D3D12CreateDevice(a.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&d))))break;a.Reset();}
 if(!d)return 3;
 ComPtr<IDXGIAdapter3> a3;ck(a.As(&a3));
 auto usage=[&](){DXGI_QUERY_VIDEO_MEMORY_INFO m{};ck(a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&m));return m.CurrentUsage;};
 D3D12_COMMAND_QUEUE_DESC qd{};ComPtr<ID3D12CommandQueue> q;ck(d->CreateCommandQueue(&qd,IID_PPV_ARGS(&q)));
 ComPtr<ID3D12CommandAllocator> ca;ck(d->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&ca)));
 ComPtr<ID3D12GraphicsCommandList> cl;ck(d->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,ca.Get(),nullptr,IID_PPV_ARGS(&cl)));ck(cl->Close());
 ComPtr<ID3D12Fence> fence;ck(d->CreateFence(0,D3D12_FENCE_FLAG_NONE,IID_PPV_ARGS(&fence)));
 HANDLE event=CreateEvent(nullptr,FALSE,FALSE,nullptr);if(!event)return 4;
 D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;hp.CreationNodeMask=hp.VisibleNodeMask=1;
 D3D12_HEAP_PROPERTIES up=hp;up.Type=D3D12_HEAP_TYPE_UPLOAD;
 std::vector<ComPtr<ID3D12Resource>> textures(n);
 UINT64 before=usage(),payload=0;unsigned converted=0,shared=0;
 const char* dedup_env=getenv("NEUROVRAM_DEDUP");
 const bool dedup=dedup_env&&std::string(dedup_env)=="1";
 const char* unique_env=getenv("NEUROVRAM_UNIQUE_TEXTURES");
 const bool unique=unique_env&&std::string(unique_env)=="1";
 struct Entry { unsigned width,height,levels; DXGI_FORMAT format; std::vector<uint8_t> bytes; ComPtr<ID3D12Resource> resource; };
 std::vector<Entry> cache; size_t cache_bytes=0;
 auto start=std::chrono::steady_clock::now();
 for(unsigned t=0;t<n;++t){
  std::vector<std::vector<uint8_t>> raw(11);nv_mip_input in[11]{};
  for(unsigned m=0;m<11;++m){unsigned w=1024>>m;raw[m].resize(size_t(w)*w*4);for(unsigned y=0;y<w;++y)for(unsigned x=0;x<w;++x){auto p=&raw[m][(size_t(y)*w+x)*4];unsigned v;
 if(unique){uint32_t hash=(x/16)*73856093u^(y/16)*19349663u^(t+1)*83492791u;hash^=hash>>16;hash*=0x7feb352du;hash^=hash>>15;v=(hash&1)?255:0;}
 else v=((x/16+y/16+t)&1)?255:0;p[0]=v;p[1]=v;p[2]=v;p[3]=255;}in[m]={raw[m].data(),size_t(w)*4,raw[m].size()};}
  nv_texture_output out{};bool ok=mode&&nv_texture_encode(NV_RGBA8,1024,1024,11,mode-1,in,&out);
  D3D12_RESOURCE_DESC rd{};rd.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;rd.Width=ok?out.width:1024;rd.Height=ok?out.height:1024;rd.DepthOrArraySize=1;rd.MipLevels=ok?out.levels:11;rd.Format=ok?DXGI_FORMAT_BC1_UNORM:DXGI_FORMAT_R8G8B8A8_UNORM;rd.SampleDesc.Count=1;
  if(dedup&&ok){
   bool hit=false;
   for(const auto& e:cache)if(e.width==rd.Width&&e.height==rd.Height&&e.levels==rd.MipLevels&&e.format==rd.Format&&e.bytes.size()==out.size&&!memcmp(e.bytes.data(),out.data,out.size)){
    textures[t]=e.resource;hit=true;break;
   }
   if(hit){++shared;++converted;nv_texture_free(&out);continue;}
  }
  ck(d->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&rd,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&textures[t])));
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp[11]{};UINT rows[11]{};UINT64 rowbytes[11]{},total=0;
  d->GetCopyableFootprints(&rd,0,rd.MipLevels,0,fp,rows,rowbytes,&total);
  D3D12_RESOURCE_DESC bd{};bd.Dimension=D3D12_RESOURCE_DIMENSION_BUFFER;bd.Width=total;bd.Height=1;bd.DepthOrArraySize=1;bd.MipLevels=1;bd.SampleDesc.Count=1;bd.Layout=D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  ComPtr<ID3D12Resource> staging;ck(d->CreateCommittedResource(&up,D3D12_HEAP_FLAG_NONE,&bd,D3D12_RESOURCE_STATE_GENERIC_READ,nullptr,IID_PPV_ARGS(&staging)));
  void* mapped=nullptr;D3D12_RANGE empty{0,0};ck(staging->Map(0,&empty,&mapped));
  for(unsigned m=0;m<rd.MipLevels;++m){const uint8_t* src=ok?out.data+out.mip[m].offset:in[m].data;size_t pitch=ok?out.mip[m].pitch:in[m].pitch;if(rowbytes[m]>pitch)return 5;for(unsigned y=0;y<rows[m];++y)memcpy((uint8_t*)mapped+fp[m].Offset+size_t(y)*fp[m].Footprint.RowPitch,src+size_t(y)*pitch,size_t(rowbytes[m]));payload+=rowbytes[m]*rows[m];}
  staging->Unmap(0,nullptr);ck(ca->Reset());ck(cl->Reset(ca.Get(),nullptr));
  for(unsigned m=0;m<rd.MipLevels;++m){D3D12_TEXTURE_COPY_LOCATION dst{},src{};dst.pResource=textures[t].Get();dst.Type=D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;dst.SubresourceIndex=m;src.pResource=staging.Get();src.Type=D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;src.PlacedFootprint=fp[m];cl->CopyTextureRegion(&dst,0,0,0,&src,nullptr);}
  D3D12_RESOURCE_BARRIER b{};b.Type=D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;b.Transition.pResource=textures[t].Get();b.Transition.Subresource=D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;b.Transition.StateBefore=D3D12_RESOURCE_STATE_COPY_DEST;b.Transition.StateAfter=D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;cl->ResourceBarrier(1,&b);
  ck(cl->Close());ID3D12CommandList* lists[]={cl.Get()};q->ExecuteCommandLists(1,lists);ck(q->Signal(fence.Get(),t+1));ck(fence->SetEventOnCompletion(t+1,event));if(WaitForSingleObject(event,INFINITE)!=WAIT_OBJECT_0)return 6;
  if(ok){
   ++converted;
   if(dedup&&out.size<=32u*1024u*1024u){
    while(!cache.empty()&&(cache.size()>=128||cache_bytes>32u*1024u*1024u-out.size)){cache_bytes-=cache.front().bytes.size();cache.erase(cache.begin());}
    cache.push_back({out.width,out.height,out.levels,rd.Format,std::vector<uint8_t>(out.data,out.data+out.size),textures[t]});cache_bytes+=out.size;
   }
  }
  nv_texture_free(&out);
 }
 auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
 UINT64 after=usage();printf("{\"mode\":%u,\"count\":%u,\"converted\":%u,\"shared\":%u,\"payload\":%llu,\"delta\":%lld,\"upload_ms\":%.3f}\n",mode,n,converted,shared,(unsigned long long)payload,(long long)after-(long long)before,ms);nv_render(d.Get(),q.Get(),ca.Get(),cl.Get(),fence.Get(),event,textures);CloseHandle(event);
}
