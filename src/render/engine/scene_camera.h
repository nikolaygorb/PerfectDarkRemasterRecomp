#pragma once

#include <array>
#include <cmath>

namespace pdr::engine::camera
{
  using Mtxf = std::array<float, 16>; // as in guest memory, m[row][column]

  struct Camera
  {
    std::array<float, 12> view{};             // world -> eye, 3x4, column vectors
    std::array<float, 16> projection{};       // eye -> clip, 4x4, column vectors
    std::array<float, 16> view_projection{};  // projection * view
    std::array<double, 3> eye{};              // camera position, world units
  };

  // False when the matrices are no perspective camera (menus, garbage).
  inline bool Build(const Mtxf &world_to_screen, const Mtxf &perspective, double scale, Camera &out)
  {
    if (!(scale > 0))
      return false;
    for (const auto *m : {&world_to_screen, &perspective})
      for (const float value : *m)
        if (!std::isfinite(value))
          return false;
    // GL perspective: w = -z (row 2, column 3 is -1), x/y scales present.
    if (std::abs(perspective[11] + 1.0f) > 1e-4f || perspective[15] != 0 || !(std::abs(perspective[0]) > 1e-3f) ||
        !(std::abs(perspective[5]) > 1e-3f))
      return false;

    double view[3][4], projection[4][4];
    for (int row = 0; row < 3; ++row)
      for (int column = 0; column < 4; ++column)
        view[row][column] = world_to_screen[column * 4 + row];
    // Transposed. The eye scale s is divided out of the clip coordinates (the same NDC), which
    // keeps w = -z in world units: the translation column divided by s.
    for (int row = 0; row < 4; ++row)
      for (int column = 0; column < 4; ++column)
        projection[row][column] = perspective[column * 4 + row] / (column == 3 ? scale : 1.0);
    // The near plane, where GL z/w = -1: n = B / (A - 1).
    const double near_distance = projection[2][3] / (projection[2][2] - 1);
    if (!(near_distance > 0) || !std::isfinite(near_distance))
      return false;
    for (int column = 0; column < 4; ++column)
      projection[2][column] = 0.5 * projection[3][column] - 0.5 * projection[2][column];

    for (int row = 0; row < 4; ++row)
      for (int column = 0; column < 4; ++column)
      {
        double value = 0;
        for (int k = 0; k < 3; ++k)
          value += projection[row][k] * view[k][column];
        if (column == 3)
          value += projection[row][3];
        out.view_projection[row * 4 + column] = float(value);
        out.projection[row * 4 + column] = float(projection[row][column]);
      }
    for (int row = 0; row < 3; ++row)
      for (int column = 0; column < 4; ++column)
        out.view[row * 4 + column] = float(view[row][column]);
    // The camera matrix is a rotation and a translation: eye = -R^T t.
    for (int axis = 0; axis < 3; ++axis)
    {
      out.eye[axis] = 0;
      for (int row = 0; row < 3; ++row)
        out.eye[axis] -= view[row][axis] * view[row][3];
    }
    return true;
  }
} // namespace pdr::engine::camera
