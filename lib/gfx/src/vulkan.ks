/// gfx.vulkan: Vulkan で描く。unsafe を書かずに使える層。
///
///     import gfx.glfw;
///     import gfx.vulkan;
///     import std.io;
///
///     glfw.Glfw g = glfw.Glfw.init().expect("GLFW");
///     glfw.WindowOptions options = glfw.WindowOptions{api: glfw.ClientApi.None};
///     glfw.Window w = g.open_window(800, 600, "三角形", options).expect("窓");
///     vulkan.Gpu gpu = vulkan.Gpu.create_for_window(g, w, "triangle").expect("Vulkan");
///     vulkan.Shader vs = gpu.create_shader(io.read_bytes("triangle.vert.spv").unwrap()).unwrap();
///     vulkan.Shader fs = gpu.create_shader(io.read_bytes("triangle.frag.spv").unwrap()).unwrap();
///     vulkan.Swapchain swapchain = gpu.create_swapchain().expect("swapchain");
///     vulkan.Pipeline pipeline = swapchain.create_pipeline(vs, fs).expect("pipeline");
///     while (!w.should_close()) {
///         g.poll_events();
///         swapchain.render(vulkan.Color{0.1, 0.1, 0.1}, (vulkan.Frame f) => f.draw(pipeline, 3))
///             .expect("描画");
///     }
///
/// 画面のない環境では Gpu.create_headless と RenderTarget（オフスクリーンに描いて、画素を読み
/// 出す）を使う。
///
/// Vulkan のオブジェクトは class で包み、使わなくなったら（デストラクタで）片付ける。オブジェクト
/// は作った Gpu を持つので、Gpu はそれらより先にはなくならない。生の層は gfx.raw.vk。
import cpp "<cstring>";
import cpp "gfx_vulkan_glfw.h";

import gfx.raw.vk;
import gfx.raw.glfw;
import gfx.glfw { Glfw, Window };

extern cpp {
    i32 volkInitialize();
    void volkLoadInstance(*vk.VkInstance_T instance);
    void volkLoadDevice(*vk.VkDevice_T device);
    i32 glfwCreateWindowSurface(*vk.VkInstance_T instance, *glfw.GLFWwindow window,
                                *const vk.VkAllocationCallbacks allocator,
                                **vk.VkSurfaceKHR_T surface);
}

extern cpp "std" {
    *void memcpy(*void dest, *const void src, usize count);
}

/// 色（0.0 から 1.0）。
public struct Color {
    f32 r;
    f32 g;
    f32 b;
    f32 a = 1.0;
}

// Vulkan の版 `VK_MAKE_API_VERSION(0, major, minor, 0)`。
u32 api_version(u32 major, u32 minor) => (major << 22) | (minor << 12);

// VkResult が成功でなければ Err。
Result<void, string> check(i32 result, string what) {
    if (result != vk.VK_SUCCESS) {
        return Err("{what} failed (VkResult {result})");
    }
    return Ok();
}

u64 kNoTimeout() => 0xFFFFFFFFFFFFFFFFu64;

// C の文字列の並び（`const char* const*`）。持っている間、ポインタが使える。
class CStrings {
    List<List<u8>> storage = [];
    List<*const u8> pointers = [];

    public CStrings(List<string> items) {
        for (auto item in items) {
            storage.push(item.c_bytes());
        }
        for (int i = 0; i < storage.len; i++) {
            pointers.push(storage[i].as_ptr());
        }
    }

    public u32 count() const => u32(pointers.len);

    public *const *const u8 data() const => pointers.as_ptr();
}

/// GPU（Vulkan のインスタンス・デバイス・キュー）。
public class Gpu {
    *vk.VkInstance_T instance = null;
    *vk.VkPhysicalDevice_T physical = null;
    *vk.VkDevice_T device = null;
    *vk.VkQueue_T queue = null;
    u32 queue_family = 0;
    *vk.VkCommandPool_T command_pool = null;
    *vk.VkSurfaceKHR_T surface = null;
    // 窓に描くなら、その窓（surface より先になくならないように持つ）と GLFW
    Window? window = null;
    Glfw? glfw_context = null;
    string name = "";

    /// 窓を使わない GPU（RenderTarget に描く）。
    public static Result<Gpu, string> create_headless(string app_name) {
        Gpu gpu = Gpu();
        gpu.create_instance(app_name, [])?;
        gpu.pick_device(false)?;
        gpu.create_device(false)?;
        return Ok(gpu);
    }

    /// 窓に描く GPU（create_swapchain で窓に描く）。
    public static Result<Gpu, string> create_for_window(Glfw context, Window window,
                                                        string app_name) {
        if (!context.vulkan_supported()) {
            return Err("GLFW cannot use Vulkan (the Vulkan driver may be missing)");
        }
        if (window.has_context()) {
            return Err("the window has an OpenGL context (open windows for Vulkan with "
                       + "WindowOptions\{api: glfw.ClientApi.None\})");
        }
        Gpu gpu = Gpu();
        gpu.glfw_context = context;
        gpu.window = window;
        gpu.create_instance(app_name, context.vulkan_extensions())?;
        unsafe {
            check(glfwCreateWindowSurface(gpu.instance, window.raw_handle(), null, &gpu.surface),
                  "creating the window surface")?;
        }
        gpu.pick_device(true)?;
        gpu.create_device(true)?;
        return Ok(gpu);
    }

    ~Gpu() {
        unsafe {
            if (device != null) {
                vk.vkDeviceWaitIdle(device);
                vk.vkDestroyCommandPool(device, command_pool, null);
                vk.vkDestroyDevice(device, null);
            }
            if (surface != null) {
                vk.vkDestroySurfaceKHR(instance, surface, null);
            }
            if (instance != null) {
                vk.vkDestroyInstance(instance, null);
            }
        }
    }

    Result<void, string> create_instance(string app_name, List<string> extensions) {
        unsafe {
            check(volkInitialize(), "loading the Vulkan loader (libvulkan)")?;
        }
        List<u8> name_bytes = app_name.c_bytes();
        List<u8> engine_bytes = "kirsch".c_bytes();
        CStrings names = CStrings(extensions);
        unsafe {
            vk.VkApplicationInfo app = vk.VkApplicationInfo{
                sType: vk.VK_STRUCTURE_TYPE_APPLICATION_INFO,
                pApplicationName: name_bytes.as_ptr(),
                pEngineName: engine_bytes.as_ptr(),
                apiVersion: api_version(1, 0),
            };
            vk.VkInstanceCreateInfo info = vk.VkInstanceCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                pApplicationInfo: &app,
                enabledExtensionCount: names.count(),
                ppEnabledExtensionNames: names.data(),
            };
            check(vk.vkCreateInstance(&info, null, &instance), "creating the Vulkan instance")?;
            volkLoadInstance(instance);
        }
        return Ok();
    }

    // 描画のできるキューを持つ GPU を選ぶ（窓に描くなら、その surface に出せるもの）。
    Result<void, string> pick_device(bool present) {
        u32 count = 0;
        List<*vk.VkPhysicalDevice_T> devices = [];
        unsafe {
            vk.vkEnumeratePhysicalDevices(instance, &count, null);
            for (u32 i = 0; i < count; i++) {
                devices.push(null);
            }
            vk.vkEnumeratePhysicalDevices(instance, &count, devices.as_mut_ptr());
        }
        for (auto candidate in devices) {
            u32 family_count = 0;
            List<vk.VkQueueFamilyProperties> families = [];
            unsafe {
                vk.vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count, null);
                for (u32 i = 0; i < family_count; i++) {
                    families.push(vk.VkQueueFamilyProperties{});
                }
                vk.vkGetPhysicalDeviceQueueFamilyProperties(candidate, &family_count,
                                                            families.as_mut_ptr());
            }
            for (u32 i = 0; i < family_count; i++) {
                if ((families[int(i)].queueFlags & vk.VK_QUEUE_GRAPHICS_BIT) == 0u32) {
                    continue;
                }
                u32 supported = vk.VK_TRUE;
                if (present) {
                    unsafe {
                        vk.vkGetPhysicalDeviceSurfaceSupportKHR(candidate, i, surface, &supported);
                    }
                }
                if (supported == vk.VK_TRUE) {
                    physical = candidate;
                    queue_family = i;
                    vk.VkPhysicalDeviceProperties props = vk.VkPhysicalDeviceProperties{};
                    unsafe {
                        vk.vkGetPhysicalDeviceProperties(candidate, &props);
                        name = props.deviceName.as_ptr().read_c_string();
                    }
                    return Ok();
                }
            }
        }
        return Err("no GPU usable for rendering was found");
    }

    Result<void, string> create_device(bool swapchain) {
        f32 priority = 1.0;
        List<string> extensions = [];
        if (swapchain) {
            extensions.push(vk.VK_KHR_SWAPCHAIN_EXTENSION_NAME);
        }
        CStrings names = CStrings(extensions);
        unsafe {
            vk.VkDeviceQueueCreateInfo queue_info = vk.VkDeviceQueueCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                queueFamilyIndex: queue_family,
                queueCount: 1,
                pQueuePriorities: &priority,
            };
            vk.VkDeviceCreateInfo info = vk.VkDeviceCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
                queueCreateInfoCount: 1,
                pQueueCreateInfos: &queue_info,
                enabledExtensionCount: names.count(),
                ppEnabledExtensionNames: names.data(),
            };
            check(vk.vkCreateDevice(physical, &info, null, &device), "creating the Vulkan device")?;
            volkLoadDevice(device);
            vk.vkGetDeviceQueue(device, queue_family, 0, &queue);
            vk.VkCommandPoolCreateInfo pool_info = vk.VkCommandPoolCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                flags: vk.VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                queueFamilyIndex: queue_family,
            };
            check(vk.vkCreateCommandPool(device, &pool_info, null, &command_pool),
                  "creating the command pool")?;
        }
        return Ok();
    }

    /// GPU の名前。
    public string device_name() const => name;

    /// GPU の仕事がすべて終わるまで待つ。
    public void wait_idle() const {
        unsafe {
            vk.vkDeviceWaitIdle(device);
        }
    }

    /// SPIR-V（glslc などでコンパイルしたシェーダ）からシェーダを作る。
    public Result<Shader, string> create_shader(List<u8> spirv) {
        if (spirv.len == 0 || spirv.len % 4 != 0) {
            return Err("the SPIR-V size is not a multiple of 4");
        }
        *vk.VkShaderModule_T module = null;
        unsafe {
            vk.VkShaderModuleCreateInfo info = vk.VkShaderModuleCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                codeSize: usize(spirv.len),
                pCode: cast<*const u32>(spirv.as_ptr()),
            };
            check(vk.vkCreateShaderModule(device, &info, null, &module), "creating the shader")?;
        }
        return Ok(Shader(this, module));
    }

    /// 窓に描くスワップチェーンを作る（create_for_window で作った GPU だけ）。
    public Result<Swapchain, string> create_swapchain() {
        if (surface == null) {
            return Err("a GPU without a window cannot create a swapchain (use create_for_window)");
        }
        Swapchain s = Swapchain(this);
        s.create_sync()?;
        s.recreate()?;
        return Ok(s);
    }

    /// オフスクリーンに描く面（RGBA、1 画素 4 バイト）を作る。
    public Result<RenderTarget, string> create_render_target(int width, int height) {
        RenderTarget t = RenderTarget(this, u32(width), u32(height));
        t.create()?;
        return Ok(t);
    }

    // 以下は同じモジュールのほかの class が使う
    public *vk.VkDevice_T raw_device() const => device;
    public *vk.VkPhysicalDevice_T raw_physical() const => physical;
    public *vk.VkQueue_T raw_queue() const => queue;
    public *vk.VkCommandPool_T raw_command_pool() const => command_pool;
    public *vk.VkSurfaceKHR_T raw_surface() const => surface;

    public (int, int) window_size() const {
        if (Window w = window) {
            return w.framebuffer_size();
        }
        return (0, 0);
    }

    // properties を持つメモリの種類の番号。
    public Result<u32, string> memory_type(u32 type_bits, u32 properties) const {
        vk.VkPhysicalDeviceMemoryProperties mem = vk.VkPhysicalDeviceMemoryProperties{};
        unsafe {
            vk.vkGetPhysicalDeviceMemoryProperties(physical, &mem);
        }
        for (u32 i = 0; i < mem.memoryTypeCount; i++) {
            bool allowed = (type_bits & (1u32 << i)) != 0u32;
            if (allowed && (mem.memoryTypes[int(i)].propertyFlags & properties) == properties) {
                return Ok(i);
            }
        }
        return Err("no suitable memory type");
    }
}

/// シェーダ（SPIR-V）。
public class Shader {
    Gpu gpu;
    *vk.VkShaderModule_T module;

    public Shader(Gpu g, *vk.VkShaderModule_T m) {
        gpu = g;
        module = m;
    }

    ~Shader() {
        gpu.wait_idle();
        unsafe {
            vk.vkDestroyShaderModule(gpu.raw_device(), module, null);
        }
    }

    public *vk.VkShaderModule_T raw_module() const => module;
}

/// 描き方（シェーダと、描く面の形式）。Swapchain / RenderTarget の create_pipeline で作り、
/// 作ったものにだけ描ける。
public class Pipeline {
    Gpu gpu;
    *vk.VkPipelineLayout_T layout = null;
    *vk.VkPipeline_T pipeline = null;

    public Pipeline(Gpu g) {
        gpu = g;
    }

    ~Pipeline() {
        // 描いている途中の 1 枚が使っているかもしれない
        gpu.wait_idle();
        unsafe {
            vk.vkDestroyPipeline(gpu.raw_device(), pipeline, null);
            vk.vkDestroyPipelineLayout(gpu.raw_device(), layout, null);
        }
    }

    public *vk.VkPipeline_T raw_pipeline() const => pipeline;

    // 頂点の入力のない（頂点シェーダが位置を決める）三角形のリストを、塗りつぶして描く。
    public Result<void, string> create(*vk.VkRenderPass_T render_pass, Shader vertex,
                                       Shader fragment) {
        List<u8> entry = "main".c_bytes();
        u32[2] dynamic = [vk.VK_DYNAMIC_STATE_VIEWPORT, vk.VK_DYNAMIC_STATE_SCISSOR];
        unsafe {
            vk.VkPipelineLayoutCreateInfo layout_info = vk.VkPipelineLayoutCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
            };
            check(vk.vkCreatePipelineLayout(gpu.raw_device(), &layout_info, null, &layout),
                  "creating the pipeline layout")?;
            vk.VkPipelineShaderStageCreateInfo[2] stages = [
                vk.VkPipelineShaderStageCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    stage: vk.VK_SHADER_STAGE_VERTEX_BIT,
                    module: vertex.raw_module(),
                    pName: entry.as_ptr(),
                },
                vk.VkPipelineShaderStageCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                    stage: vk.VK_SHADER_STAGE_FRAGMENT_BIT,
                    module: fragment.raw_module(),
                    pName: entry.as_ptr(),
                },
            ];
            vk.VkPipelineVertexInputStateCreateInfo vertex_input =
                vk.VkPipelineVertexInputStateCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
                };
            vk.VkPipelineInputAssemblyStateCreateInfo assembly =
                vk.VkPipelineInputAssemblyStateCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
                    topology: vk.VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                };
            vk.VkPipelineViewportStateCreateInfo viewport = vk.VkPipelineViewportStateCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                viewportCount: 1,
                scissorCount: 1,
            };
            vk.VkPipelineRasterizationStateCreateInfo raster =
                vk.VkPipelineRasterizationStateCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
                    polygonMode: vk.VK_POLYGON_MODE_FILL,
                    cullMode: vk.VK_CULL_MODE_NONE,
                    frontFace: vk.VK_FRONT_FACE_CLOCKWISE,
                    lineWidth: 1.0,
                };
            vk.VkPipelineMultisampleStateCreateInfo multisample =
                vk.VkPipelineMultisampleStateCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                    rasterizationSamples: vk.VK_SAMPLE_COUNT_1_BIT,
                };
            vk.VkPipelineColorBlendAttachmentState blend_attachment =
                vk.VkPipelineColorBlendAttachmentState{
                    colorWriteMask: vk.VK_COLOR_COMPONENT_R_BIT | vk.VK_COLOR_COMPONENT_G_BIT |
                                    vk.VK_COLOR_COMPONENT_B_BIT | vk.VK_COLOR_COMPONENT_A_BIT,
                };
            vk.VkPipelineColorBlendStateCreateInfo blend = vk.VkPipelineColorBlendStateCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                attachmentCount: 1,
                pAttachments: &blend_attachment,
            };
            vk.VkPipelineDynamicStateCreateInfo dynamic_state =
                vk.VkPipelineDynamicStateCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                    dynamicStateCount: 2,
                    pDynamicStates: dynamic.as_ptr(),
                };
            vk.VkGraphicsPipelineCreateInfo info = vk.VkGraphicsPipelineCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
                stageCount: 2,
                pStages: stages.as_ptr(),
                pVertexInputState: &vertex_input,
                pInputAssemblyState: &assembly,
                pViewportState: &viewport,
                pRasterizationState: &raster,
                pMultisampleState: &multisample,
                pColorBlendState: &blend,
                pDynamicState: &dynamic_state,
                layout: layout,
                renderPass: render_pass,
            };
            check(vk.vkCreateGraphicsPipelines(gpu.raw_device(), null, 1, &info, null, &pipeline),
                  "creating the pipeline")?;
        }
        return Ok();
    }
}

/// 描いている 1 枚。render に渡す関数の中で使う。
public struct Frame {
    *vk.VkCommandBuffer_T command_buffer;
    u32 width;
    u32 height;

    /// pipeline で、頂点を vertex_count 個（三角形なら 3 の倍数）描く。
    public void draw(Pipeline pipeline, u32 vertex_count) const {
        unsafe {
            vk.VkViewport viewport = vk.VkViewport{
                width: f32(width),
                height: f32(height),
                maxDepth: 1.0,
            };
            vk.VkRect2D scissor = vk.VkRect2D{extent: vk.VkExtent2D{width: width, height: height}};
            vk.vkCmdBindPipeline(command_buffer, vk.VK_PIPELINE_BIND_POINT_GRAPHICS,
                                 pipeline.raw_pipeline());
            vk.vkCmdSetViewport(command_buffer, 0, 1, &viewport);
            vk.vkCmdSetScissor(command_buffer, 0, 1, &scissor);
            vk.vkCmdDraw(command_buffer, vertex_count, 1, 0, 0);
        }
    }

    /// 描く面の大きさ（画素）。
    public (u32, u32) size() const => (width, height);
}

// 色の面 1 枚を描く render pass。final_layout は描いた後の面の使い方。
Result<*vk.VkRenderPass_T, string> create_render_pass(Gpu gpu, u32 format, u32 final_layout) {
    *vk.VkRenderPass_T pass = null;
    unsafe {
        vk.VkAttachmentDescription attachment = vk.VkAttachmentDescription{
            format: format,
            samples: vk.VK_SAMPLE_COUNT_1_BIT,
            loadOp: vk.VK_ATTACHMENT_LOAD_OP_CLEAR,
            storeOp: vk.VK_ATTACHMENT_STORE_OP_STORE,
            stencilLoadOp: vk.VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            stencilStoreOp: vk.VK_ATTACHMENT_STORE_OP_DONT_CARE,
            initialLayout: vk.VK_IMAGE_LAYOUT_UNDEFINED,
            finalLayout: final_layout,
        };
        vk.VkAttachmentReference color = vk.VkAttachmentReference{
            attachment: 0,
            layout: vk.VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        };
        vk.VkSubpassDescription subpass = vk.VkSubpassDescription{
            pipelineBindPoint: vk.VK_PIPELINE_BIND_POINT_GRAPHICS,
            colorAttachmentCount: 1,
            pColorAttachments: &color,
        };
        vk.VkSubpassDependency dependency = vk.VkSubpassDependency{
            srcSubpass: vk.VK_SUBPASS_EXTERNAL,
            dstSubpass: 0,
            srcStageMask: vk.VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            dstStageMask: vk.VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
            dstAccessMask: vk.VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
        };
        vk.VkRenderPassCreateInfo info = vk.VkRenderPassCreateInfo{
            sType: vk.VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
            attachmentCount: 1,
            pAttachments: &attachment,
            subpassCount: 1,
            pSubpasses: &subpass,
            dependencyCount: 1,
            pDependencies: &dependency,
        };
        check(vk.vkCreateRenderPass(gpu.raw_device(), &info, null, &pass), "creating the render pass")?;
    }
    return Ok(pass);
}

Result<*vk.VkImageView_T, string> create_view(Gpu gpu, *vk.VkImage_T image, u32 format) {
    *vk.VkImageView_T view = null;
    unsafe {
        vk.VkImageViewCreateInfo info = vk.VkImageViewCreateInfo{
            sType: vk.VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            image: image,
            viewType: vk.VK_IMAGE_VIEW_TYPE_2D,
            format: format,
            subresourceRange: vk.VkImageSubresourceRange{
                aspectMask: vk.VK_IMAGE_ASPECT_COLOR_BIT,
                levelCount: 1,
                layerCount: 1,
            },
        };
        check(vk.vkCreateImageView(gpu.raw_device(), &info, null, &view), "creating the image view")?;
    }
    return Ok(view);
}

Result<*vk.VkFramebuffer_T, string> create_framebuffer(Gpu gpu, *vk.VkRenderPass_T pass,
                                                       *vk.VkImageView_T view, u32 width,
                                                       u32 height) {
    *vk.VkFramebuffer_T framebuffer = null;
    unsafe {
        vk.VkFramebufferCreateInfo info = vk.VkFramebufferCreateInfo{
            sType: vk.VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            renderPass: pass,
            attachmentCount: 1,
            pAttachments: &view,
            width: width,
            height: height,
            layers: 1,
        };
        check(vk.vkCreateFramebuffer(gpu.raw_device(), &info, null, &framebuffer),
              "creating the framebuffer")?;
    }
    return Ok(framebuffer);
}

Result<*vk.VkCommandBuffer_T, string> allocate_command_buffer(Gpu gpu) {
    *vk.VkCommandBuffer_T buffer = null;
    unsafe {
        vk.VkCommandBufferAllocateInfo info = vk.VkCommandBufferAllocateInfo{
            sType: vk.VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
            commandPool: gpu.raw_command_pool(),
            level: vk.VK_COMMAND_BUFFER_LEVEL_PRIMARY,
            commandBufferCount: 1,
        };
        check(vk.vkAllocateCommandBuffers(gpu.raw_device(), &info, &buffer),
              "creating the command buffer")?;
    }
    return Ok(buffer);
}

// command_buffer に、framebuffer を clear で塗ってから commands で描く render pass を記録する。
void record_render_pass(*vk.VkCommandBuffer_T command_buffer, *vk.VkRenderPass_T pass,
                        *vk.VkFramebuffer_T framebuffer, u32 width, u32 height, Color clear,
                        fn(Frame) commands) {
    unsafe {
        vk.VkClearValue clear_value = vk.VkClearValue{
            color: vk.VkClearColorValue{float32: [clear.r, clear.g, clear.b, clear.a]},
        };
        vk.VkRenderPassBeginInfo begin = vk.VkRenderPassBeginInfo{
            sType: vk.VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
            renderPass: pass,
            framebuffer: framebuffer,
            renderArea: vk.VkRect2D{extent: vk.VkExtent2D{width: width, height: height}},
            clearValueCount: 1,
            pClearValues: &clear_value,
        };
        vk.vkCmdBeginRenderPass(command_buffer, &begin, vk.VK_SUBPASS_CONTENTS_INLINE);
    }
    commands(Frame{command_buffer, width, height});
    unsafe {
        vk.vkCmdEndRenderPass(command_buffer);
    }
}

/// 窓に描くスワップチェーン。
public class Swapchain {
    Gpu gpu;
    *vk.VkSwapchainKHR_T swapchain = null;
    *vk.VkRenderPass_T render_pass = null;
    u32 format = 0;
    u32 width = 0;
    u32 height = 0;
    List<*vk.VkImageView_T> views = [];
    List<*vk.VkFramebuffer_T> framebuffers = [];
    List<*vk.VkSemaphore_T> render_finished = [];
    *vk.VkSemaphore_T image_available = null;
    *vk.VkFence_T in_flight = null;
    *vk.VkCommandBuffer_T command_buffer = null;

    public Swapchain(Gpu g) {
        gpu = g;
    }

    ~Swapchain() {
        gpu.wait_idle();
        destroy_images();
        unsafe {
            *vk.VkDevice_T device = gpu.raw_device();
            vk.vkDestroySwapchainKHR(device, swapchain, null);
            vk.vkDestroyRenderPass(device, render_pass, null);
            vk.vkDestroySemaphore(device, image_available, null);
            vk.vkDestroyFence(device, in_flight, null);
        }
    }

    /// このスワップチェーンに描くパイプラインを作る。
    public Result<Pipeline, string> create_pipeline(Shader vertex, Shader fragment) {
        Pipeline p = Pipeline(gpu);
        p.create(render_pass, vertex, fragment)?;
        return Ok(p);
    }

    /// 描く面の大きさ（画素）。
    public (u32, u32) size() const => (width, height);

    /// 1 枚描いて窓に出す。clear で塗ってから commands で描く。窓の大きさが変わったときは、
    /// スワップチェーンを作り直して、その 1 枚は描かない。
    public Result<void, string> render(Color clear, fn(Frame) commands) {
        u32 index = 0;
        unsafe {
            *vk.VkDevice_T device = gpu.raw_device();
            vk.vkWaitForFences(device, 1, &in_flight, vk.VK_TRUE, kNoTimeout());
            i32 acquired = vk.vkAcquireNextImageKHR(device, swapchain, kNoTimeout(),
                                                    image_available, null, &index);
            if (acquired == vk.VK_ERROR_OUT_OF_DATE_KHR) {
                return recreate();
            }
            if (acquired != vk.VK_SUBOPTIMAL_KHR) {
                check(acquired, "acquiring the swapchain image")?;
            }
            vk.vkResetFences(device, 1, &in_flight);
            vk.vkResetCommandBuffer(command_buffer, 0);
            vk.VkCommandBufferBeginInfo begin = vk.VkCommandBufferBeginInfo{
                sType: vk.VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
            };
            check(vk.vkBeginCommandBuffer(command_buffer, &begin), "beginning command recording")?;
        }
        record_render_pass(command_buffer, render_pass, framebuffers[int(index)], width, height,
                           clear, commands);
        unsafe {
            check(vk.vkEndCommandBuffer(command_buffer), "recording commands")?;
            *vk.VkSemaphore_T finished = render_finished[int(index)];
            u32 wait_stage = vk.VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
            vk.VkSubmitInfo submit = vk.VkSubmitInfo{
                sType: vk.VK_STRUCTURE_TYPE_SUBMIT_INFO,
                waitSemaphoreCount: 1,
                pWaitSemaphores: &image_available,
                pWaitDstStageMask: &wait_stage,
                commandBufferCount: 1,
                pCommandBuffers: &command_buffer,
                signalSemaphoreCount: 1,
                pSignalSemaphores: &finished,
            };
            check(vk.vkQueueSubmit(gpu.raw_queue(), 1, &submit, in_flight), "submitting the draw")?;
            vk.VkPresentInfoKHR present = vk.VkPresentInfoKHR{
                sType: vk.VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                waitSemaphoreCount: 1,
                pWaitSemaphores: &finished,
                swapchainCount: 1,
                pSwapchains: &swapchain,
                pImageIndices: &index,
            };
            i32 presented = vk.vkQueuePresentKHR(gpu.raw_queue(), &present);
            if (presented == vk.VK_ERROR_OUT_OF_DATE_KHR || presented == vk.VK_SUBOPTIMAL_KHR) {
                return recreate();
            }
            check(presented, "presenting to the window")?;
        }
        return Ok();
    }

    public Result<void, string> create_sync() {
        command_buffer = allocate_command_buffer(gpu)?;
        unsafe {
            *vk.VkDevice_T device = gpu.raw_device();
            vk.VkSemaphoreCreateInfo semaphore = vk.VkSemaphoreCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
            };
            check(vk.vkCreateSemaphore(device, &semaphore, null, &image_available),
                  "creating the semaphore")?;
            vk.VkFenceCreateInfo fence = vk.VkFenceCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                flags: vk.VK_FENCE_CREATE_SIGNALED_BIT,
            };
            check(vk.vkCreateFence(device, &fence, null, &in_flight), "creating the fence")?;
        }
        return Ok();
    }

    void destroy_images() {
        unsafe {
            *vk.VkDevice_T device = gpu.raw_device();
            for (auto framebuffer in framebuffers) {
                vk.vkDestroyFramebuffer(device, framebuffer, null);
            }
            for (auto view in views) {
                vk.vkDestroyImageView(device, view, null);
            }
            for (auto semaphore in render_finished) {
                vk.vkDestroySemaphore(device, semaphore, null);
            }
        }
        framebuffers.clear();
        views.clear();
        render_finished.clear();
    }

    // 窓の今の大きさでスワップチェーンを作り直す。
    public Result<void, string> recreate() {
        (int, int) size = gpu.window_size();
        while (size.0 == 0 || size.1 == 0) {
            // 最小化しているあいだは待つ
            unsafe {
                glfw.glfwWaitEvents();
            }
            size = gpu.window_size();
        }
        gpu.wait_idle();
        destroy_images();
        *vk.VkPhysicalDevice_T physical = gpu.raw_physical();
        *vk.VkSurfaceKHR_T surface = gpu.raw_surface();
        *vk.VkDevice_T device = gpu.raw_device();
        vk.VkSurfaceCapabilitiesKHR caps = vk.VkSurfaceCapabilitiesKHR{};
        u32 format_count = 0;
        List<vk.VkSurfaceFormatKHR> formats = [];
        unsafe {
            vk.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps);
            vk.vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &format_count, null);
            for (u32 i = 0; i < format_count; i++) {
                formats.push(vk.VkSurfaceFormatKHR{});
            }
            vk.vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &format_count,
                                                    formats.as_mut_ptr());
        }
        if (formats.len == 0) {
            return Err("no image format can be shown in the window");
        }
        vk.VkSurfaceFormatKHR chosen = formats[0];
        for (auto f in formats) {
            if (f.format == vk.VK_FORMAT_B8G8R8A8_SRGB &&
                f.colorSpace == vk.VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosen = f;
            }
        }
        if (render_pass == null) {
            format = chosen.format;
            render_pass = create_render_pass(gpu, format, vk.VK_IMAGE_LAYOUT_PRESENT_SRC_KHR)?;
        }
        width = caps.currentExtent.width;
        height = caps.currentExtent.height;
        if (width == 0xFFFFFFFFu32) {
            width = u32(size.0);
            height = u32(size.1);
        }
        u32 image_count = caps.minImageCount + 1;
        if (caps.maxImageCount > 0u32 && image_count > caps.maxImageCount) {
            image_count = caps.maxImageCount;
        }
        *vk.VkSwapchainKHR_T old = swapchain;
        unsafe {
            vk.VkSwapchainCreateInfoKHR info = vk.VkSwapchainCreateInfoKHR{
                sType: vk.VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
                surface: surface,
                minImageCount: image_count,
                imageFormat: format,
                imageColorSpace: chosen.colorSpace,
                imageExtent: vk.VkExtent2D{width: width, height: height},
                imageArrayLayers: 1,
                imageUsage: vk.VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
                imageSharingMode: vk.VK_SHARING_MODE_EXCLUSIVE,
                preTransform: caps.currentTransform,
                compositeAlpha: vk.VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
                presentMode: vk.VK_PRESENT_MODE_FIFO_KHR,
                clipped: vk.VK_TRUE,
                oldSwapchain: old,
            };
            check(vk.vkCreateSwapchainKHR(device, &info, null, &swapchain),
                  "creating the swapchain")?;
            if (old != null) {
                vk.vkDestroySwapchainKHR(device, old, null);
            }
        }
        u32 count = 0;
        List<*vk.VkImage_T> images = [];
        unsafe {
            vk.vkGetSwapchainImagesKHR(device, swapchain, &count, null);
            for (u32 i = 0; i < count; i++) {
                images.push(null);
            }
            vk.vkGetSwapchainImagesKHR(device, swapchain, &count, images.as_mut_ptr());
        }
        for (auto image in images) {
            *vk.VkImageView_T view = create_view(gpu, image, format)?;
            views.push(view);
            framebuffers.push(create_framebuffer(gpu, render_pass, view, width, height)?);
            *vk.VkSemaphore_T semaphore = null;
            unsafe {
                vk.VkSemaphoreCreateInfo info = vk.VkSemaphoreCreateInfo{
                    sType: vk.VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
                };
                check(vk.vkCreateSemaphore(device, &info, null, &semaphore), "creating the semaphore")?;
            }
            render_finished.push(semaphore);
        }
        return Ok();
    }
}

/// オフスクリーンに描く面（RGBA8、1 画素 4 バイト）。描いた後で画素を読み出せる。
public class RenderTarget {
    Gpu gpu;
    u32 width;
    u32 height;
    *vk.VkImage_T image = null;
    *vk.VkDeviceMemory_T image_memory = null;
    *vk.VkImageView_T view = null;
    *vk.VkRenderPass_T render_pass = null;
    *vk.VkFramebuffer_T framebuffer = null;
    *vk.VkBuffer_T readback = null;
    *vk.VkDeviceMemory_T readback_memory = null;
    *vk.VkCommandBuffer_T command_buffer = null;
    *vk.VkFence_T fence = null;

    public RenderTarget(Gpu g, u32 w, u32 h) {
        gpu = g;
        width = w;
        height = h;
    }

    ~RenderTarget() {
        gpu.wait_idle();
        unsafe {
            *vk.VkDevice_T device = gpu.raw_device();
            vk.vkDestroyFence(device, fence, null);
            vk.vkDestroyBuffer(device, readback, null);
            vk.vkFreeMemory(device, readback_memory, null);
            vk.vkDestroyFramebuffer(device, framebuffer, null);
            vk.vkDestroyRenderPass(device, render_pass, null);
            vk.vkDestroyImageView(device, view, null);
            vk.vkDestroyImage(device, image, null);
            vk.vkFreeMemory(device, image_memory, null);
        }
    }

    /// 描く面の大きさ（画素）。
    public (u32, u32) size() const => (width, height);

    /// この面に描くパイプラインを作る。
    public Result<Pipeline, string> create_pipeline(Shader vertex, Shader fragment) {
        Pipeline p = Pipeline(gpu);
        p.create(render_pass, vertex, fragment)?;
        return Ok(p);
    }

    public Result<void, string> create() {
        u32 format = vk.VK_FORMAT_R8G8B8A8_UNORM;
        *vk.VkDevice_T device = gpu.raw_device();
        vk.VkMemoryRequirements image_req = vk.VkMemoryRequirements{};
        unsafe {
            vk.VkImageCreateInfo info = vk.VkImageCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
                imageType: vk.VK_IMAGE_TYPE_2D,
                format: format,
                extent: vk.VkExtent3D{width: width, height: height, depth: 1},
                mipLevels: 1,
                arrayLayers: 1,
                samples: vk.VK_SAMPLE_COUNT_1_BIT,
                tiling: vk.VK_IMAGE_TILING_OPTIMAL,
                usage: vk.VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | vk.VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                sharingMode: vk.VK_SHARING_MODE_EXCLUSIVE,
                initialLayout: vk.VK_IMAGE_LAYOUT_UNDEFINED,
            };
            check(vk.vkCreateImage(device, &info, null, &image), "creating the image")?;
            vk.vkGetImageMemoryRequirements(device, image, &image_req);
        }
        u32 image_type = gpu.memory_type(image_req.memoryTypeBits,
                                         vk.VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)?;
        unsafe {
            vk.VkMemoryAllocateInfo alloc = vk.VkMemoryAllocateInfo{
                sType: vk.VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                allocationSize: image_req.size,
                memoryTypeIndex: image_type,
            };
            check(vk.vkAllocateMemory(device, &alloc, null, &image_memory), "allocating memory")?;
            check(vk.vkBindImageMemory(device, image, image_memory, 0u64), "binding memory")?;
        }
        view = create_view(gpu, image, format)?;
        render_pass = create_render_pass(gpu, format, vk.VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL)?;
        framebuffer = create_framebuffer(gpu, render_pass, view, width, height)?;

        // 読み出し用のバッファ（CPU から読める）
        u64 bytes = u64(width) * u64(height) * 4u64;
        vk.VkMemoryRequirements buffer_req = vk.VkMemoryRequirements{};
        unsafe {
            vk.VkBufferCreateInfo info = vk.VkBufferCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                size: bytes,
                usage: vk.VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                sharingMode: vk.VK_SHARING_MODE_EXCLUSIVE,
            };
            check(vk.vkCreateBuffer(device, &info, null, &readback), "creating the buffer")?;
            vk.vkGetBufferMemoryRequirements(device, readback, &buffer_req);
        }
        u32 buffer_type = gpu.memory_type(buffer_req.memoryTypeBits,
                                          vk.VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                              vk.VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)?;
        unsafe {
            vk.VkMemoryAllocateInfo alloc = vk.VkMemoryAllocateInfo{
                sType: vk.VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                allocationSize: buffer_req.size,
                memoryTypeIndex: buffer_type,
            };
            check(vk.vkAllocateMemory(device, &alloc, null, &readback_memory), "allocating memory")?;
            check(vk.vkBindBufferMemory(device, readback, readback_memory, 0u64),
                  "binding memory")?;
        }
        command_buffer = allocate_command_buffer(gpu)?;
        unsafe {
            vk.VkFenceCreateInfo fence_info = vk.VkFenceCreateInfo{
                sType: vk.VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
            };
            check(vk.vkCreateFence(device, &fence_info, null, &fence), "creating the fence")?;
        }
        return Ok();
    }

    /// clear で塗ってから commands で描き、描き終わるまで待つ。
    public Result<void, string> render(Color clear, fn(Frame) commands) {
        *vk.VkDevice_T device = gpu.raw_device();
        unsafe {
            vk.vkResetCommandBuffer(command_buffer, 0);
            vk.VkCommandBufferBeginInfo begin = vk.VkCommandBufferBeginInfo{
                sType: vk.VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                flags: vk.VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT,
            };
            check(vk.vkBeginCommandBuffer(command_buffer, &begin), "beginning command recording")?;
        }
        record_render_pass(command_buffer, render_pass, framebuffer, width, height, clear,
                           commands);
        unsafe {
            vk.VkBufferImageCopy region = vk.VkBufferImageCopy{
                imageSubresource: vk.VkImageSubresourceLayers{
                    aspectMask: vk.VK_IMAGE_ASPECT_COLOR_BIT,
                    layerCount: 1,
                },
                imageExtent: vk.VkExtent3D{width: width, height: height, depth: 1},
            };
            vk.vkCmdCopyImageToBuffer(command_buffer, image,
                                      vk.VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback, 1,
                                      &region);
            check(vk.vkEndCommandBuffer(command_buffer), "recording commands")?;
            vk.VkSubmitInfo submit = vk.VkSubmitInfo{
                sType: vk.VK_STRUCTURE_TYPE_SUBMIT_INFO,
                commandBufferCount: 1,
                pCommandBuffers: &command_buffer,
            };
            check(vk.vkQueueSubmit(gpu.raw_queue(), 1, &submit, fence), "submitting the draw")?;
            check(vk.vkWaitForFences(device, 1, &fence, vk.VK_TRUE, kNoTimeout()),
                  "waiting for the draw")?;
            vk.vkResetFences(device, 1, &fence);
        }
        return Ok();
    }

    /// 最後に描いた画素（RGBA、左上から行の順。1 画素 4 バイト）。
    public List<u8> read_pixels() const {
        usize bytes = usize(width) * usize(height) * 4;
        List<u8> pixels = [];
        for (usize i = 0; i < bytes; i++) {
            pixels.push(0);
        }
        unsafe {
            *void data = null;
            vk.vkMapMemory(gpu.raw_device(), readback_memory, 0u64, u64(bytes), 0, &data);
            memcpy(cast<*void>(pixels.as_mut_ptr()), data, bytes);
            vk.vkUnmapMemory(gpu.raw_device(), readback_memory);
        }
        return pixels;
    }
}
