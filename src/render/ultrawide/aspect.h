#pragma once

namespace pdr::ultrawide
{
  void FollowRequest(); // at the start of a frame

  // How much narrower things made for 16:9 are drawn to look the same once widened; 1 at 16:9.
  float NarrowScale();
} // namespace pdr::ultrawide
