cmake_minimum_required(VERSION 3.16)
project(ArithmeticCompression CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(ac
    src/main.cpp
    src/SymbolModel.cpp
    src/ArithmeticEncoder.cpp
    src/ArithmeticDecoder.cpp
    src/Entropy.cpp
    src/Huffman.cpp
    src/Memory.cpp
)

target_include_directories(ac PRIVATE src)

enable_testing()

add_executable(tests
    src/tests.cpp
    src/SymbolModel.cpp
    src/ArithmeticEncoder.cpp
    src/ArithmeticDecoder.cpp
    src/Entropy.cpp
    src/Huffman.cpp
    src/Memory.cpp
)

target_include_directories(tests PRIVATE src)

add_test(NAME roundtrip_tests COMMAND tests)
