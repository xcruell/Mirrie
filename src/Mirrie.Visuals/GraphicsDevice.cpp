#include "GraphicsDevice.h"

#include <d3d11sdklayers.h>
#include <wil/result.h>

namespace mirrie
{

GraphicsDevice GraphicsDevice::Create()
{
    GraphicsDevice graphics;
    const auto create = [&](D3D_DRIVER_TYPE type, UINT flags) {
        constexpr D3D_FEATURE_LEVEL Level = D3D_FEATURE_LEVEL_11_0;
        return D3D11CreateDevice(nullptr, type, nullptr, flags, &Level, 1, D3D11_SDK_VERSION,
                                 graphics.device.put(), nullptr, graphics.context.put());
    };
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#ifdef _DEBUG
    if (SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_NULL, nullptr, D3D11_CREATE_DEVICE_DEBUG,
                                    nullptr, 0, D3D11_SDK_VERSION, nullptr, nullptr, nullptr)))
    {
        flags |= D3D11_CREATE_DEVICE_DEBUG;
    }
#endif
    const HRESULT result = create(D3D_DRIVER_TYPE_HARDWARE, flags);
    if (result == DXGI_ERROR_UNSUPPORTED)
    {
        THROW_IF_FAILED(create(D3D_DRIVER_TYPE_WARP, flags));
    }
    else
    {
        THROW_IF_FAILED(result);
    }
    return graphics;
}

bool GraphicsDevice::IsLost(HRESULT result) noexcept
{
    return result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET ||
           result == DXGI_ERROR_DEVICE_HUNG || result == DXGI_ERROR_DRIVER_INTERNAL_ERROR;
}

} // namespace mirrie
