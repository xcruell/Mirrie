#pragma once

#include <d3d11.h>
#include <wil/com.h>

namespace mirrie
{

// The graphics card, for one thread at a time.
struct GraphicsDevice
{
    wil::com_ptr<ID3D11Device> device;
    wil::com_ptr<ID3D11DeviceContext> context;

    // In a debug build with the checks of Direct3D, if they are installed. Without a graphics card, for
    // example in a virtual machine, the processor draws.
    [[nodiscard]] static GraphicsDevice Create();

    // Whether everything has to be built anew, because the graphics card was reset or removed.
    [[nodiscard]] static bool IsLost(HRESULT result) noexcept;
};

} // namespace mirrie
