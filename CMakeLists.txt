cmake_minimum_required(VERSION 3.21)
project(bite_qstep_can LANGUAGES CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "The SocketCAN demo requires Linux.")
endif()

include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

FetchContent_Declare(bite
    URL https://github.com/teruyamato0731/bite-cpp/releases/download/v0.7.0/bite-cpp-0.7.0.tar.gz
    URL_HASH SHA256=52a514bab9689919ae42e3959ab0c4332abecadfb6f0ecda306bac9c7f8329e8
)
FetchContent_Declare(qstep
    URL https://github.com/teruyamato0731/qstep-cpp/releases/download/v0.1.0/qstep-cpp-0.1.0.tar.gz
    URL_HASH SHA256=03453decdbcd0a70d1283b80bf0b6de44a2844118ef364cdb285869a57ea2adb
)
FetchContent_MakeAvailable(bite qstep)

foreach(target IN ITEMS host device protocol_test)
    add_executable(${target} ${target}.cpp)
    target_compile_features(${target} PRIVATE cxx_std_23)
    target_link_libraries(${target} PRIVATE bite::bite qstep::qstep)
endforeach()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(protocol_test PRIVATE -fno-exceptions -fno-rtti)
endif()

enable_testing()
add_test(NAME protocol COMMAND protocol_test)
