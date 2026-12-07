cmake_minimum_required(VERSION 3.20)

set(CMAKE_ASM_NASM_OBJECT_FORMAT elf32)

project(Kanha
        VERSION 0.1.0
        LANGUAGES C ASM_NASM 
)

set(CMAKE_ASM_NASM_FLAGS "-f elf32")
set(CMAKE_C_FLAGS "-m32 -ffreestanding -g -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables")

set(BUILD_DIR ${CMAKE_BINARY_DIR})
option(KANHA_TEACHING "Build Kanha's QEMU teaching tools and kernel trace" OFF)
set(KANHA_VM_POLICY "eager" CACHE STRING "Anonymous memory allocation policy")
set_property(CACHE KANHA_VM_POLICY PROPERTY STRINGS eager demand-zero)
if(NOT KANHA_VM_POLICY STREQUAL "eager" AND NOT KANHA_VM_POLICY STREQUAL "demand-zero")
    message(FATAL_ERROR "Unknown Kanha memory allocation policy '${KANHA_VM_POLICY}'")
endif()
set(KANHA_SCHEDULER "rr" CACHE STRING "Scheduler policy")
set_property(CACHE KANHA_SCHEDULER PROPERTY STRINGS rr fcfs)
set(schedulerPolicy_rr schedulerRoundRobin)
set(schedulerPolicy_fcfs schedulerFcfs)
if(NOT DEFINED schedulerPolicy_${KANHA_SCHEDULER})
    message(FATAL_ERROR "Unknown Kanha scheduler '${KANHA_SCHEDULER}'")
endif()
set(KANHA_WORK_FS "ext2" CACHE STRING "Filesystem at /work")
set_property(CACHE KANHA_WORK_FS PROPERTY STRINGS ext2 ramfs)
if(NOT KANHA_WORK_FS STREQUAL "ext2" AND NOT KANHA_WORK_FS STREQUAL "ramfs")
    message(FATAL_ERROR "Unknown Kanha /work filesystem '${KANHA_WORK_FS}'")
endif()
set(KANHA_CACHE_POLICY "lru" CACHE STRING "Block cache replacement policy")
set_property(CACHE KANHA_CACHE_POLICY PROPERTY STRINGS lru fifo)
set(cachePolicy_lru cacheLru)
set(cachePolicy_fifo cacheFifo)
if(NOT DEFINED cachePolicy_${KANHA_CACHE_POLICY})
    message(FATAL_ERROR "Unknown Kanha cache policy '${KANHA_CACHE_POLICY}'")
endif()
option(KANHA_CACHE_DEMO "Run the Lab 10 cache workload before mounting ext2" OFF)
if(KANHA_CACHE_DEMO AND NOT KANHA_TEACHING)
    message(FATAL_ERROR "The cache demo requires KANHA_TEACHING")
endif()

set(USER_BIN_DIR "${BUILD_DIR}/bin")
if(KANHA_TEACHING)
    set(USER_BIN_DIR "${BUILD_DIR}/lab-bin")
endif()

# Compile common user runtime libraries 
add_custom_command(
    OUTPUT ${BUILD_DIR}/userCrt0.o
    COMMAND nasm -f elf32 ${CMAKE_SOURCE_DIR}/user/lib/crt0.asm -o ${BUILD_DIR}/userCrt0.o
    DEPENDS ${CMAKE_SOURCE_DIR}/user/lib/crt0.asm
    COMMENT "Building user crt0.o"
    VERBATIM
)

add_custom_command(
    OUTPUT ${BUILD_DIR}/userStdio.o
    COMMAND gcc -m32 -ffreestanding -g -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -I${CMAKE_SOURCE_DIR}/user/lib -I${CMAKE_SOURCE_DIR}/kernel/syscall -MMD -MF "${BUILD_DIR}/userStdio.d" -MQ "${BUILD_DIR}/userStdio.o" -c ${CMAKE_SOURCE_DIR}/user/lib/stdio.c -o ${BUILD_DIR}/userStdio.o
    DEPENDS ${CMAKE_SOURCE_DIR}/user/lib/stdio.c ${CMAKE_SOURCE_DIR}/user/lib/stdio.h
    COMMENT "Building user stdio.o"
    DEPFILE "${BUILD_DIR}/userStdio.d"
    VERBATIM
)

add_custom_command(
    OUTPUT ${BUILD_DIR}/userUlib.o
    COMMAND gcc -m32 -ffreestanding -g -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -I${CMAKE_SOURCE_DIR}/user/lib -I${CMAKE_SOURCE_DIR}/kernel/syscall -MMD -MF "${BUILD_DIR}/userUlib.d" -MQ "${BUILD_DIR}/userUlib.o" -c ${CMAKE_SOURCE_DIR}/user/lib/ulib.c -o ${BUILD_DIR}/userUlib.o
    DEPENDS ${CMAKE_SOURCE_DIR}/user/lib/ulib.c ${CMAKE_SOURCE_DIR}/user/lib/ulib.h ${CMAKE_SOURCE_DIR}/kernel/syscall/syscallNum.h ${CMAKE_SOURCE_DIR}/kernel/syscall/openFlags.h
    COMMENT "Building user ulib.o"
    DEPFILE "${BUILD_DIR}/userUlib.d"
    VERBATIM
)

add_custom_command(
    OUTPUT ${BUILD_DIR}/userString.o
    COMMAND gcc -m32 -ffreestanding -g -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -I${CMAKE_SOURCE_DIR}/user/lib -I${CMAKE_SOURCE_DIR}/kernel/syscall -MMD -MF "${BUILD_DIR}/userString.d" -MQ "${BUILD_DIR}/userString.o" -c ${CMAKE_SOURCE_DIR}/user/lib/string.c -o ${BUILD_DIR}/userString.o
    DEPENDS ${CMAKE_SOURCE_DIR}/user/lib/string.c ${CMAKE_SOURCE_DIR}/user/lib/string.h
    COMMENT "Building user string.o"
    DEPFILE "${BUILD_DIR}/userString.d"
    VERBATIM
)

add_custom_command(
    OUTPUT ${BUILD_DIR}/userTimer.o
    COMMAND gcc -m32 -ffreestanding -g -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -I${CMAKE_SOURCE_DIR}/user/lib -I${CMAKE_SOURCE_DIR}/kernel/syscall -MMD -MF "${BUILD_DIR}/userTimer.d" -MQ "${BUILD_DIR}/userTimer.o" -c ${CMAKE_SOURCE_DIR}/user/lib/timer.c -o ${BUILD_DIR}/userTimer.o
    DEPENDS ${CMAKE_SOURCE_DIR}/user/lib/timer.c ${CMAKE_SOURCE_DIR}/user/lib/timer.h ${CMAKE_SOURCE_DIR}/kernel/syscall/syscallNum.h
    COMMENT "Building user timer.o"
    DEPFILE "${BUILD_DIR}/userTimer.d"
    VERBATIM
)

set(USER_COMMON_OBJS
    ${BUILD_DIR}/userCrt0.o
    ${BUILD_DIR}/userStdio.o
    ${BUILD_DIR}/userUlib.o
    ${BUILD_DIR}/userString.o
    ${BUILD_DIR}/userTimer.o
)

macro(build_user_program name)
    add_custom_command(
        OUTPUT ${USER_BIN_DIR}/${name}
        COMMAND ${CMAKE_COMMAND} -E make_directory ${USER_BIN_DIR}
        COMMAND gcc -m32 -ffreestanding -g -fno-pic -fno-pie -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables -I${CMAKE_SOURCE_DIR}/user/lib -I${CMAKE_SOURCE_DIR}/kernel/syscall -MMD -MF "${BUILD_DIR}/${name}.d" -MQ "${USER_BIN_DIR}/${name}" -c ${CMAKE_SOURCE_DIR}/user/bin/${name}.c -o ${BUILD_DIR}/${name}.o
        COMMAND ld -m elf_i386 -T ${CMAKE_SOURCE_DIR}/user/lib/user.ld -no-pie ${USER_COMMON_OBJS} ${BUILD_DIR}/${name}.o -o ${BUILD_DIR}/${name}.elf
        COMMAND objcopy -O binary ${BUILD_DIR}/${name}.elf ${USER_BIN_DIR}/${name}
        DEPENDS ${CMAKE_SOURCE_DIR}/user/bin/${name}.c ${USER_COMMON_OBJS} ${CMAKE_SOURCE_DIR}/user/lib/user.ld
        COMMENT "Building user program ${name}"
        DEPFILE "${BUILD_DIR}/${name}.d"
        VERBATIM
    )
    list(APPEND USER_PROGRAMS ${USER_BIN_DIR}/${name})
endmacro()

# User programs compilation
build_user_program(help)
build_user_program(shell)
build_user_program(ls)
build_user_program(cat)
build_user_program(touch)
build_user_program(clear)
build_user_program(mkdir)
build_user_program(writefile)
build_user_program(time)
if(KANHA_TEACHING)
    build_user_program(fault)
    build_user_program(sleepdemo)
    build_user_program(sched-compare)
    build_user_program(vm-demo)
    build_user_program(pipe-demo)
endif()

if(KANHA_TEACHING)
    set(LAB_SEED "${BUILD_DIR}/lab-seed.img")
    set(DISK_IMAGE "${BUILD_DIR}/lab-root.img")
    add_custom_command(
        OUTPUT "${LAB_SEED}"
        COMMAND ${CMAKE_COMMAND} -E rm -f "${LAB_SEED}.tmp"
        COMMAND python3 "${CMAKE_SOURCE_DIR}/tools/populateDisk.py"
                        "${LAB_SEED}.tmp" "${USER_BIN_DIR}"
        COMMAND ${CMAKE_COMMAND} -E rename "${LAB_SEED}.tmp" "${LAB_SEED}"
        DEPENDS ${USER_PROGRAMS} "${CMAKE_SOURCE_DIR}/tools/populateDisk.py"
        COMMENT "Building the teaching disk template"
        VERBATIM
    )
    add_custom_target(populateDisk ALL
        COMMAND python3 "${CMAKE_SOURCE_DIR}/tools/lab.py" init
        DEPENDS "${LAB_SEED}"
        WORKING_DIRECTORY "${BUILD_DIR}"
        VERBATIM
    )
else()
    set(DISK_IMAGE "${CMAKE_SOURCE_DIR}/disk.img")
    add_custom_target(populateDisk ALL
        COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/populateDisk.py ${DISK_IMAGE} ${BUILD_DIR}/bin
        DEPENDS ${USER_PROGRAMS}
        COMMENT "Installing user binaries into disk.img (/bin)"
        VERBATIM
    )
endif()

add_executable(kernel.elf
    kernel/arch/x86/boot/start.asm
    kernel/core/kernel.c
    kernel/lib/math.c
    kernel/mm/pmm.c
    kernel/drivers/vga.c
    kernel/drivers/mouse.c
    kernel/drivers/keyboard.c
    kernel/drivers/stdin.c
    kernel/drivers/serial.c
    kernel/drivers/ata.c
    kernel/drivers/ataBlock.c
    kernel/arch/x86/hardware/pic.c
    kernel/arch/x86/hardware/timer.c
    kernel/arch/x86/hardware/tss.c
    kernel/arch/x86/hardware/paging.asm
    kernel/arch/x86/interrupts/isr.asm
    kernel/arch/x86/interrupts/idt.c
    kernel/arch/x86/interrupts/exception.c
    kernel/mm/paging.c
    kernel/mm/addressSpace.c
    kernel/mm/anonymous.c
    kernel/mm/heap.c
    kernel/lib/kprintf.c
    kernel/lib/string.c
    kernel/task/lock.c
    kernel/task/thread.c
    kernel/task/switch.asm
    kernel/task/scheduler.c
    kernel/task/policy/roundRobin.c
    kernel/task/policy/fcfs.c
    kernel/task/process.c
    kernel/syscall/switch.asm
    kernel/syscall/syscall.c
    kernel/fs/vfs.c
    kernel/fs/descriptor.c
    kernel/fs/pipe.c
    kernel/fs/bcache.c
    kernel/fs/cachePolicy.c
    kernel/fs/ext2.c
    kernel/fs/ramfs.c
)

target_link_options(kernel.elf PRIVATE
    -no-pie -nostdlib -Wl,-m,elf_i386 "-Wl,-T,${CMAKE_SOURCE_DIR}/linker/linker.ld" -Wl,--oformat=elf32-i386
)
set_property(TARGET kernel.elf APPEND PROPERTY LINK_DEPENDS "${CMAKE_SOURCE_DIR}/linker/linker.ld")

target_compile_definitions(kernel.elf PRIVATE KANHA_SCHEDULER_POLICY=${schedulerPolicy_${KANHA_SCHEDULER}})
target_compile_definitions(kernel.elf PRIVATE KANHA_CACHE_POLICY=${cachePolicy_${KANHA_CACHE_POLICY}})
if(KANHA_VM_POLICY STREQUAL "demand-zero")
    target_compile_definitions(kernel.elf PRIVATE KANHA_DEMAND_ZERO)
endif()
if(KANHA_WORK_FS STREQUAL "ramfs")
    target_compile_definitions(kernel.elf PRIVATE KANHA_WORK_RAMFS)
endif()

if(KANHA_CACHE_DEMO)
    target_sources(kernel.elf PRIVATE kernel/fs/cacheDemo.c)
    target_compile_definitions(kernel.elf PRIVATE KANHA_CACHE_DEMO)
endif()

if(KANHA_TEACHING)
    target_sources(kernel.elf PRIVATE kernel/core/trace.c)
    target_compile_definitions(kernel.elf PRIVATE KANHA_TEACHING)
endif()

target_include_directories(kernel.elf 
    PRIVATE
    kernel
    kernel/arch/x86
)

add_custom_command(TARGET kernel.elf POST_BUILD
    COMMAND objcopy -O binary $<TARGET_FILE:kernel.elf> ${BUILD_DIR}/kernel.bin
    COMMENT "Converting kernel.elf to kernel.bin"
    VERBATIM
)

add_custom_command(TARGET kernel.elf POST_BUILD
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/makeHeader.py
                    ${BUILD_DIR}/kernel.bin
                    ${BUILD_DIR}/header.bin
    COMMENT "Generating header.bin"
    VERBATIM
)


add_custom_command(OUTPUT ${BUILD_DIR}/boot.bin
    COMMAND nasm -f bin ${CMAKE_SOURCE_DIR}/boot/boot.asm -o ${BUILD_DIR}/boot.bin
    DEPENDS ${CMAKE_SOURCE_DIR}/boot/boot.asm
    VERBATIM
)

# Final image
add_custom_target(kanha.img ALL
    COMMAND python3 ${CMAKE_SOURCE_DIR}/tools/makeImage.py
                    ${BUILD_DIR}/boot.bin
                    ${BUILD_DIR}/header.bin
                    ${BUILD_DIR}/kernel.bin
                    ${BUILD_DIR}/kanha.img
    DEPENDS kernel.elf ${BUILD_DIR}/boot.bin populateDisk
    COMMENT "Building Kanha"
    VERBATIM
)

if(KANHA_TEACHING)
    add_custom_target(lab-run
        COMMAND python3 "${CMAKE_SOURCE_DIR}/tools/lab.py" run
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-debug
        COMMAND python3 "${CMAKE_SOURCE_DIR}/tools/lab.py" debug
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-reset
        COMMAND python3 "${CMAKE_SOURCE_DIR}/tools/lab.py" reset
        DEPENDS populateDisk
        WORKING_DIRECTORY "${BUILD_DIR}"
        VERBATIM
    )
    add_custom_target(lab-check
        COMMAND python3 "${CMAKE_SOURCE_DIR}/tools/lab.py" check
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-schedule
        COMMAND python3 -B "${CMAKE_SOURCE_DIR}/tools/lab_schedule.py" "${KANHA_SCHEDULER}"
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-filesystem
        COMMAND python3 -B "${CMAKE_SOURCE_DIR}/tools/lab_filesystem.py" "${KANHA_WORK_FS}" "${KANHA_SCHEDULER}"
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-vm
        COMMAND python3 -B "${CMAKE_SOURCE_DIR}/tools/lab_vm.py" "${KANHA_VM_POLICY}"
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-ipc
        COMMAND python3 -B "${CMAKE_SOURCE_DIR}/tools/lab_ipc.py"
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
    add_custom_target(lab-exercise
        COMMAND python3 -B "${CMAKE_SOURCE_DIR}/tools/lab_exercise.py" "${CMAKE_SOURCE_DIR}"
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
endif()

if(KANHA_CACHE_DEMO)
    add_custom_target(lab-cache
        COMMAND python3 -B "${CMAKE_SOURCE_DIR}/tools/lab_cache.py" "${KANHA_CACHE_POLICY}"
        DEPENDS kanha.img
        WORKING_DIRECTORY "${BUILD_DIR}"
        USES_TERMINAL
        VERBATIM
    )
endif()

# Run
add_custom_target(run
    COMMAND qemu-system-i386 -m 512M -drive file=${BUILD_DIR}/kanha.img,format=raw,index=0,media=disk -drive file=${DISK_IMAGE},format=raw,index=1,media=disk -global i8042.kbd-throttle=on -no-reboot -serial stdio
    DEPENDS kanha.img
    COMMENT "Running Kanha"
)

# Run-nox 
add_custom_target(run-nox  
    COMMAND clear
    COMMAND qemu-system-i386 -m 512M -drive file=${BUILD_DIR}/kanha.img,format=raw,index=0,media=disk -drive file=${DISK_IMAGE},format=raw,index=1,media=disk -global i8042.kbd-throttle=on -no-reboot -nographic -serial mon:stdio
    DEPENDS kanha.img
    COMMENT "Running Kanha in terminal (no GUI)"
)
                   
# Debug
add_custom_target(debug
    COMMAND qemu-system-i386
            -m 512M
            -drive file=${BUILD_DIR}/kanha.img,format=raw,index=0,media=disk
            -drive file=${DISK_IMAGE},format=raw,index=1,media=disk
            -global i8042.kbd-throttle=on
            -serial stdio
            -S
            -gdb tcp::1234
    DEPENDS kanha.img
    COMMENT "Debugging Kanha on port 1234"
)

# Clear
add_custom_target(clear
    COMMAND cmake --build ${CMAKE_BINARY_DIR} --target clean
    COMMENT "Cleaning build files"
)
