// A call between two functions of the same shared library. Compile as the library is:
//   g++-15 -O2 -fPIC -S -masm=intel -o - interposition.cpp
// then add -fno-semantic-interposition, or -fvisibility=hidden, and compare.

int scale(int raw) { return raw * 3; }

int scale_and_offset(int raw) { return scale(raw) + 100; }
