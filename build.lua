newoption { trigger = "vkarch", value = "ARCH", description = "Vulkan architecture", allowed = { { "x64", "64-bit" }, { "x86", "32-bit" } } }
local vkarch = _OPTIONS["vkarch"] or "x64"
local make_dir = vkarch == "x86" and "build/vulkan-x86/makefiles" or "build/makefiles"
local bin_dir = vkarch == "x86" and "build/vulkan-x86/bin" or "build/bin"
local obj_dir = vkarch == "x86" and "build/vulkan-x86/bin-int" or "build/bin-int"
workspace "vlither"
	location (make_dir)
	configurations { "debug", "release" }
	architecture (vkarch == "x86" and "x86" or "x86_64")

	project "glfw"
		location (make_dir)
		kind "staticlib"
		toolset "gcc"
		language "c"
		objdir (obj_dir)
		targetdir (bin_dir)
		files {
			"glfw/src/context.c",
			"glfw/src/init.c",
			"glfw/src/input.c",
			"glfw/src/monitor.c",
			"glfw/src/platform.c",
			"glfw/src/vulkan.c",
			"glfw/src/window.c",
			"glfw/src/egl_context.c",
			"glfw/src/osmesa_context.c",
			"glfw/src/null_init.c",
			"glfw/src/null_monitor.c",
			"glfw/src/null_window.c",
			"glfw/src/null_joystick.c",
		}

		filter "system:windows"
			defines { 
				"_GLFW_WIN32"
			}
			files {
				"glfw/src/win32_module.c",
				"glfw/src/win32_time.c",
				"glfw/src/win32_thread.c",

				"glfw/src/win32_init.c",
				"glfw/src/win32_joystick.c",
				"glfw/src/win32_monitor.c",
				"glfw/src/win32_window.c",
				"glfw/src/wgl_context.c"
			}
		
		filter "system:linux"
			defines { 
				"_GLFW_X11"
			}
			files {
				"glfw/src/posix_module.c",
				"glfw/src/posix_time.c",
				"glfw/src/posix_thread.c",

				"glfw/src/x11_init.c",
				"glfw/src/linux_joystick.c",
				"glfw/src/x11_monitor.c",
				"glfw/src/x11_window.c",
				"glfw/src/xkb_unicode.c",
				"glfw/src/glx_context.c",
				"glfw/src/posix_poll.c"
			}
		
		filter "configurations:debug"
			optimize "off"
			symbols "on"

		filter "configurations:release"
			linkoptions "-static"
			optimize "speed"
			symbols "off"
	
	project "ignite"
		location (make_dir)
		kind "staticlib"
		toolset "gcc"
		language "c"
		objdir (obj_dir)
		targetdir (bin_dir)

		defines {
			"GLFW_INCLUDE_NONE",
			"GLFW_INCLUDE_VULKAN"
		}

		files { "ignite/src/**.c", "ignite/src/**.cpp" }
		includedirs {"glfw/include", os.host() == "windows" and os.getenv("VULKAN_SDK") and path.join(os.getenv("VULKAN_SDK"), "Include") or "" }

		filter { "configurations:release" }
			linkoptions "-static"
			optimize "speed"
			symbols "off"	
		
		filter { "configurations:debug" }
			optimize "off"
			symbols "on"

	project "app"
		location (make_dir)
		kind "consoleapp"
		toolset "gcc"
		language "c"
		objdir (obj_dir)
		targetdir (bin_dir)

		defines {
			"GLFW_INCLUDE_NONE",
			"GLFW_INCLUDE_VULKAN"
		}
		if vkarch == "x86" then
			defines { "VLITHER_VULKAN_32" }
		end
		
		includedirs { "ignite/src", "glfw/include", os.host() == "windows" and os.getenv("VULKAN_SDK") and path.join(os.getenv("VULKAN_SDK"), "Include") or "" }
		files { "app/src/**.c", "app/src/**.cpp" }
		removefiles { "app/src/external/cimgui/imgui/imgui_impl_dx11.cpp" }

		filter { "system:linux" }
			links { "ignite", "glfw", "vulkan", "stdc++", "m", "pthread" }
		filter { "system:windows" }
			local vulkan_sdk = os.getenv("VULKAN_SDK")
			if vulkan_sdk and vkarch ~= "x86" then
				libdirs { vulkan_sdk .. "/Lib" }
			end
			if vkarch == "x86" then
				links { "ignite", "glfw", "vulkan-1", "stdc++", "m", "gdi32", "wsock32", "ws2_32" }
			else
				links { "ignite", "glfw", "vulkan-1", "stdc++", "m", "gdi32", "wsock32", "ws2_32" }
			end
		
		filter { "configurations:release", "system:windows" }
			kind "WindowedApp"
			postbuildcommands {
				'mkdir -p "%{cfg.targetdir}/app/res" "%{cfg.targetdir}/ignite/res"',
				'cp -R "' .. path.getabsolute("app/res") .. '/." "%{cfg.targetdir}/app/res/"',
				'cp -R "' .. path.getabsolute("ignite/res") .. '/." "%{cfg.targetdir}/ignite/res/"'
			}
			if vkarch == "x86" then
				linkoptions { "-static-libgcc", "-Wl,-Bstatic", "-lwinpthread", "-Wl,-Bdynamic" }
			else
				linkoptions "-static"
			end
			optimize "speed"
			symbols "off"
		
		filter { "configurations:release", "system:linux" }
			optimize "speed"
			symbols "off"	
		
		filter { "configurations:debug" }
			optimize "off"
			symbols "on"
