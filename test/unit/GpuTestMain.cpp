// S1591 — GPU/BACKGROUND lane (RAIL 2) doctest main.
// ---------------------------------------------------------------------------
// vaml-gpu-tests is a SEPARATE executable from the CI exes: it owns the test
// that DRIVES THE PHYSICAL GPU — bootstraps a headless Vulkan device, builds the
// real UiScene (Solid/Border) pipelines, creates a vaml::presentation::RenderTarget
// (offscreen), calls RenderTarget::render() -> the actual GPU-emitted ImageBuffer,
// and asserts the extracted device pixels (GpuDeviceRender_test.cpp). The CI exes
// carry no such device raster (the CPU reference compositor, GroupComposite, is a
// CI regression in vaml-vulkan-tests — REV 12 §6.1 reverted the "hollow" move).
//
// It is BUILT green on BOTH CI lanes (it must compile everywhere) but is NOT a
// CTest/GH lane — it is RUN only on this box by build\verify_s1591_gpu.cmd.
// ---------------------------------------------------------------------------
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest/doctest.h"
