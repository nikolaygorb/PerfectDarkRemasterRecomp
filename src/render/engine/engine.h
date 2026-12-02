#pragma once

namespace pdr::engine
{
  void ConfigureRenderer(); // before the GPU plugin starts: the SDK's defaults this game differs from
  void Initialize();        // after the XEX is loaded (the GPU plugin is up)
  void Shutdown();          // stops the scene stream
} // namespace pdr::engine
