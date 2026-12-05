# SigDsp

A library of C++20 DSP classes, with a C# wrapper to come.

## Conventions

- Audio classes are templates on the sample type, `float` or `double` (the `Sample` concept in `SigDsp/Sample.h`),
  instantiated for both in the library. Their code stays in `.cpp` files.
- Multichannel audio is passed as `ChannelView<T>` (`SigDsp/ChannelView.h`), a non-owning view of planar channel
  pointers and a frame count. Use `ChannelView<const T>` for input; a host's `float**` builds either directly. A
  single channel is a `std::span<T>`.
- Sizes and counts are `size_t`.

## Classes

- **`SigDsp::PitchShifter<T>`** (`SigDsp/PitchShifter.h`): polyphonic pitch shifter, a correlation-spliced delay line
  with pick-attack re-sync. Mono or stereo, no allocation in `Process()`. Derived from TONE3000's PitchShift
  (MIT, see THIRD-PARTY-NOTICES.txt).

## Building

The C++ library is a CMake project:

```
cmake -S . -B build
cmake --build build --config Release
```

To use it from another CMake project, add this repository (for example as a submodule) and link the `SigDsp` target:

```
add_subdirectory(Dependencies/SigDsp SigDsp)
target_link_libraries(MyTarget PRIVATE SigDsp)
```

The C# wrapper is in `CSharp/`.

## License

MIT (see LICENSE). Third-party notices are in THIRD-PARTY-NOTICES.txt.
