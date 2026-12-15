#include <windows.h>
#include <d3d12.h>
#include <dxgi1_4.h>
#include <wrl/client.h>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <algorithm>
#include <string>
using Microsoft::WRL::ComPtr;
static void ck(HRESULT hr) { if (FAILED(hr)) { std::fprintf(stderr,"HRESULT %08lx\n",(unsigned long)hr); std::exit(1); } }
int main(int argc,char** argv) {
    unsigned n=argc>1?unsigned(std::atoi(argv[1])):128;
    if (!n || n>512 || argc<4) { std::fprintf(stderr,"usage: benchmark count bc7|bc1 committed|placed\n"); return 2; }
    bool bc1=std::string(argv[2])=="bc1", placed=std::string(argv[3])=="placed";
    ComPtr<IDXGIFactory4> factory; ck(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    ComPtr<IDXGIAdapter1> adapter;
    ComPtr<ID3D12Device> device;
    for(UINT i=0;factory->EnumAdapters1(i,&adapter)!=DXGI_ERROR_NOT_FOUND;++i) {
        DXGI_ADAPTER_DESC1 a{}; ck(adapter->GetDesc1(&a));
        if (!(a.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) && SUCCEEDED(D3D12CreateDevice(adapter.Get(),D3D_FEATURE_LEVEL_11_0,IID_PPV_ARGS(&device)))) break;
        adapter.Reset();
    }
    if (!device) return 3;
    ComPtr<IDXGIAdapter3> a3; ck(adapter.As(&a3));
    auto usage=[&](){DXGI_QUERY_VIDEO_MEMORY_INFO m{};ck(a3->QueryVideoMemoryInfo(0,DXGI_MEMORY_SEGMENT_GROUP_LOCAL,&m));return m.CurrentUsage;};
    D3D12_RESOURCE_DESC d{};d.Dimension=D3D12_RESOURCE_DIMENSION_TEXTURE2D;d.Width=1024;d.Height=1024;d.DepthOrArraySize=1;d.MipLevels=11;d.Format=bc1?DXGI_FORMAT_BC1_UNORM:DXGI_FORMAT_BC7_UNORM;d.SampleDesc.Count=1;d.Layout=D3D12_TEXTURE_LAYOUT_UNKNOWN;
    D3D12_HEAP_PROPERTIES hp{};hp.Type=D3D12_HEAP_TYPE_DEFAULT;hp.CreationNodeMask=hp.VisibleNodeMask=1;
    auto ai=device->GetResourceAllocationInfo(0,1,&d);
    if (!ai.Alignment || ai.SizeInBytes==UINT64_MAX) return 4;
    UINT64 stride=(ai.SizeInBytes+ai.Alignment-1)/ai.Alignment*ai.Alignment;
    UINT64 before=usage();
    ComPtr<ID3D12Heap> heap;
    if(placed){D3D12_HEAP_DESC hd{};hd.SizeInBytes=stride*n;hd.Properties=hp;hd.Alignment=ai.Alignment;hd.Flags=D3D12_HEAP_FLAG_ALLOW_ONLY_NON_RT_DS_TEXTURES;ck(device->CreateHeap(&hd,IID_PPV_ARGS(&heap)));}
    std::vector<ComPtr<ID3D12Resource>> textures(n);
    for(unsigned i=0;i<n;++i) {
        if(placed) ck(device->CreatePlacedResource(heap.Get(),stride*i,&d,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&textures[i])));
        else ck(device->CreateCommittedResource(&hp,D3D12_HEAP_FLAG_NONE,&d,D3D12_RESOURCE_STATE_COPY_DEST,nullptr,IID_PPV_ARGS(&textures[i])));
    }
    UINT64 after=usage();
    std::printf("{\"count\":%u,\"format\":\"%s\",\"allocation\":\"%s\",\"bytes_per_texture\":%llu,\"heap_stride\":%llu,\"local_before\":%llu,\"local_after\":%llu,\"delta\":%lld}\n",n,bc1?"bc1":"bc7",placed?"placed":"committed",(unsigned long long)ai.SizeInBytes,(unsigned long long)stride,(unsigned long long)before,(unsigned long long)after,(long long)after-(long long)before);
    return 0;
}
