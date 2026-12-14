# Deck Adventure

卡组构筑冒险的 C++17 工程。使用 CMake 3.20 或更新版本，在已配置编译器的终端运行以下命令。

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```
