cmake_minimum_required(VERSION 3.22.1)
project(cyber3ds_core LANGUAGES CXX)

# Keep the bounded mixed A32/Thumb execution path in the Android native library.

add_library(cyber3ds_core SHARED
    cyber_core.cpp
    dual_cpu_execution.cpp
    cpu_module.cpp
    cpu_module_execution.cpp
    cpu_module_mixed.cpp
    arm_decoder.cpp
    arm_cp15_decoder.cpp
    arm_cp15_execution.cpp
    arm_condition.cpp
    arm_cpu_state.cpp
    arm_condition_state.cpp
    arm_alu.cpp
    arm_data_processing.cpp
    arm_instruction_step.cpp
    arm_memory_bus.cpp
    arm_tcm_region.cpp
    arm_tcm_memory.cpp
    arm_memory_transfer.cpp
    arm_branch.cpp
    arm_stack_init.cpp
    arm_unified_step.cpp
    arm_instruction_fetch.cpp
    arm_thumb_fetch.cpp
    arm_thumb_decoder.cpp
    arm_thumb_executor.cpp
    arm_thumb_memory.cpp
    arm_thumb_step.cpp
    arm_program_step.cpp
    arm_program_run.cpp
    arm_mixed_program_run.cpp
    framebuffer.cpp
    dual_screen_display.cpp
    gpu_rasterizer.cpp
    gpu_command_processor.cpp
    touch_input.cpp
    input_state.cpp
    input_snapshot.cpp
    input_port.cpp
    memory_manager.cpp
    audio_pcm_queue.cpp
)

target_compile_features(cyber3ds_core PRIVATE cxx_std_17)
target_compile_options(cyber3ds_core PRIVATE -Wall -Wextra -Werror)
