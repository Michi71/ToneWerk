cmake_minimum_required(VERSION 3.22)
project(tonewerk_host_tools)
add_executable(embed_bank embed_bank.cpp)
target_compile_features(embed_bank PRIVATE cxx_std_17)
