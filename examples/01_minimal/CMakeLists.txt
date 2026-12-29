add_executable(microui-sdl3-example-minimal main.c)

target_link_libraries(microui-sdl3-example-minimal PRIVATE microui-sdl3 SDL3::SDL3)
