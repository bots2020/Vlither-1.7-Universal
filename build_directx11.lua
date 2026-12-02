-- Independent Windows/Direct3D build; the Vulkan SDK is not required.
newoption { trigger = "arch", value = "ARCH", description = "Target architecture (x64 or x86)", allowed = { { "x64", "64-bit" }, { "x86", "32-bit" } } }
local target_arch = _OPTIONS["arch"] or "x64"
workspace "vlither_dx11"
    location ("build/directx11/" .. target_arch .. "/makefiles")
    configurations { "debug", "release" }
    architecture (target_arch == "x86" and "x86" or "x86_64")
    system "windows"

    project "glfw_dx11"
        kind "staticlib"
        language "C"
        toolset "gcc"
        objdir ("build/directx11/" .. target_arch .. "/obj/%{cfg.buildcfg}/%{prj.name}")
        targetdir ("build/directx11/" .. target_arch .. "/bin/%{cfg.buildcfg}")
        defines { "_GLFW_WIN32" }
        files {
            "glfw/src/context.c", "glfw/src/init.c", "glfw/src/input.c", "glfw/src/monitor.c",
            "glfw/src/platform.c", "glfw/src/vulkan.c", "glfw/src/window.c", "glfw/src/egl_context.c",
            "glfw/src/osmesa_context.c", "glfw/src/null_init.c", "glfw/src/null_monitor.c",
            "glfw/src/null_window.c", "glfw/src/null_joystick.c", "glfw/src/win32_module.c",
            "glfw/src/win32_time.c", "glfw/src/win32_thread.c", "glfw/src/win32_init.c",
            "glfw/src/win32_joystick.c", "glfw/src/win32_monitor.c", "glfw/src/win32_window.c", "glfw/src/wgl_context.c"
        }
        filter "configurations:release"
            optimize "speed"
        filter "configurations:debug"
            symbols "on"
        filter {}

    project "vlither_dx11"
        kind "ConsoleApp"
        language "C++"
        toolset "gcc"
        targetname ("Vlither-1.7-DirectX11-" .. target_arch)
        objdir ("build/directx11/" .. target_arch .. "/obj/%{cfg.buildcfg}/%{prj.name}")
        targetdir ("build/directx11/" .. target_arch .. "/bin/%{cfg.buildcfg}")
        defines { "VLITHER_D3D11", "GLFW_INCLUDE_NONE" }
        includedirs { "ignite/src", "glfw/include", "backend/direct3d11" }
        files { "app/src/**.c", "app/src/**.cpp", "ignite/src/**.c", "backend/direct3d11/**.cpp" }
        removefiles {
            "app/src/rendering/**.c", "app/src/external/cimgui/imgui/imgui_impl_vulkan.cpp",
            "ignite/src/graphics/ig_context.c", "ignite/src/graphics/ig_texture.c",
            "ignite/src/graphics/ig_buffer.c", "ignite/src/graphics/ig_dbuffer.c"
        }
        links { "glfw_dx11", "d3d11", "dxgi", "gdi32", "wsock32", "ws2_32", "imm32" }
        filter "configurations:release"
            optimize "speed"
            linkoptions { "-static" }
            kind "WindowedApp"
            postbuildcommands {
                'mkdir -p "%{cfg.targetdir}/app/res" "%{cfg.targetdir}/ignite/res"',
                'cp -R "' .. path.getabsolute("app/res") .. '/." "%{cfg.targetdir}/app/res/"',
                'cp -R "' .. path.getabsolute("ignite/res") .. '/." "%{cfg.targetdir}/ignite/res/"'
            }
        filter "configurations:debug"
            symbols "on"
        filter {}
