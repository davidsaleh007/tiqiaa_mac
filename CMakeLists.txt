cmake_minimum_required(VERSION 3.16)
project(tiqiaa_driver C)

set(CMAKE_C_STANDARD 99)

# Find required packages
find_package(PkgConfig REQUIRED)
pkg_check_modules(LIBUSB REQUIRED libusb-1.0)

# Platform-specific settings
if(APPLE)
    find_library(COREFOUNDATION_LIBRARY CoreFoundation)
    find_library(IOKIT_LIBRARY IOKit)
    set(PLATFORM_LIBS ${COREFOUNDATION_LIBRARY} ${IOKIT_LIBRARY})
elseif(UNIX)
    find_package(Threads REQUIRED)
    set(PLATFORM_LIBS Threads::Threads)
endif()

# Include directories
include_directories(${LIBUSB_INCLUDE_DIRS})
include_directories(include)

# Source files
set(SOURCES
    src/tiqiaa_driver.c
    src/usb_comm.c
    src/ir_protocol.c
    src/platform_utils.c
)

# Create the library
add_library(tiqiaa SHARED ${SOURCES})
target_link_libraries(tiqiaa ${LIBUSB_LIBRARIES} ${PLATFORM_LIBS})

# Create example applications
add_executable(tiqiaa_send examples/send_example.c)
target_link_libraries(tiqiaa_send tiqiaa)

add_executable(tiqiaa_capture examples/capture_example.c)
target_link_libraries(tiqiaa_capture tiqiaa)

# Install targets
install(TARGETS tiqiaa DESTINATION lib)
install(FILES include/tiqiaa_driver.h DESTINATION include)