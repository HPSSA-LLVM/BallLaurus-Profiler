# Path Profiler

- [Efficient Path Profiling](https://citeseerx.ist.psu.edu/viewdoc/download?doi=10.1.1.40.3040&rep=rep1&type=pdf)

## Creating Pass `.so` files

```bash
$ cmake -DLT_LLVM_INSTALL_DIR=$HOME/Documents/llvm-workdir/llvm-project/build -B build
$ cd build
$ cmake --build . -- -j10
```

## Merging Profile data.

```
$ llvm-profdata merge -o default.profdata ./default_8393953611813736952_0.profraw
$ llvm-profdata show default.profdata
```

## LLVM Install

This works with `clang-13` and below upto `clang-10`.

```bash
clang version 13.0.1 (https://github.com/llvm/llvm-project 75e33f71c2dae584b13a7d1186ae0a038ba98838)
Target: x86_64-unknown-linux-gnu
Thread model: posix
InstalledDir: /usr/local/bin
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/10
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/11
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/8
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/9
Selected GCC installation: /usr/lib/gcc/x86_64-linux-gnu/11
Candidate multilib: .;@m64
Candidate multilib: 32;@m32
Candidate multilib: x32;@mx32
Selected multilib: .;@m64
Found CUDA installation: /usr/local/cuda-11.8, version 11.2

OR

clang version 19.0.0git (https://github.com/llvm/llvm-project.git 3496927edcd0685807351ba88a7e2cfb006e1c0d)
Target: x86_64-unknown-linux-gnu
Thread model: posix
InstalledDir: /home/slkd108/llvm-project/build/bin
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/10
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/8
Found candidate GCC installation: /usr/lib/gcc/x86_64-linux-gnu/9
Selected GCC installation: /usr/lib/gcc/x86_64-linux-gnu/10
Candidate multilib: .;@m64
Candidate multilib: 32;@m32
Candidate multilib: x32;@mx32
Selected multilib: .;@m64
```

```bash
# Install ninja-build ninja and cmake first.
$ cmake -G "Ninja" build \
  -DLLVM_ENABLE_PROJECTS="llvm;clang;clang-tools-extra;polly" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLLVM_ENABLE_ASSERTIONS=ON \
  -DLLVM_CCACHE_BUILD=OFF \
  -DLLVM_BUILD_TESTS=ON \
  -DLLVM_ENABLE_RUNTIMES="compiler-rt" \
  -DLLVM_INSTALL_UTILS=ON \
  -B build -S llvm


$ cd build && ninja -j10 all

$ sudo ninja -j6 install
```

## Running an example.

Change the example name in `Makefile`.
Building the passes and plugins with CMAKE. Creates a `.so` file for each pass as plugin.

```bash
$ rm -rf build
$ cmake -DLT_LLVM_INSTALL_DIR=${HOME}/llvm-project/build -DCMAKE_BUILD_TYPE=Release -S . -B build;
$ cd build
$ cmake --build . -- -j10
```

## Running LLVM-LIT Test.

### Arbitrary Pass

```bash
cmake -DCMAKE_C_COMPILER=$HOME/llvm-project/build/bin/clang \
      -DCMAKE_CXX_COMPILER=$HOME/llvm-project/build/bin/clang++ \
      -DTEST_SUITE_EXTRA_C_FLAGS="-fpass-plugin=$HOME/Documents/llvm-workdir/BallLaurus-Profiler/build/SimplePass.cpp.so -rtlib=compiler-rt -lgcc_s -lgcc" \
      -DTEST_SUITE_EXTRA_CXX_FLAGS="-fpass-plugin=$HOME/Documents/llvm-workdir/BallLaurus-Profiler/build/SimplePass.cpp.so -rtlib=compiler-rt -lgcc_s -lgcc" \
      -DTEST_SUITE_COLLECT_STATS=ON \
      -DTEST_SUITE_PROFILE_GENERATE=OFF \
      -S ../test-suite -B .

cmake --build . -- -j10
$HOME/llvm-project/build/bin/llvm-lit -v -j10 -o custom_results.json .
```

### Baseline

```bash
cmake -DCMAKE_C_COMPILER=$HOME/llvm-project/build/bin/clang \
      -DCMAKE_CXX_COMPILER=$HOME/llvm-project/build/bin/clang++ \
      -DTEST_SUITE_EXTRA_C_FLAGS="-rtlib=compiler-rt -lgcc_s -lgcc" \
      -DTEST_SUITE_EXTRA_CXX_FLAGS="-rtlib=compiler-rt -lgcc_s -lgcc" \
      -DTEST_SUITE_COLLECT_STATS=ON \
      -DTEST_SUITE_PROFILE_GENERATE=OFF \
      -S ../test-suite -B .

cmake --build . -- -j10
$HOME/llvm-project/build/bin/llvm-lit -v -j10 -o baseline_results.json .
```
