use crate::contract::*;
use crate::scene::Scene;
use std::path::Path;
use std::time::{Duration, Instant};

const LAVAPIPE_ICD_DIR: &str = "/usr/share/vulkan/icd.d/";
const LAVAPIPE_ICD_PREFIX: &str = "lvp_icd";
const READBACK_BYTES: u64 = 4 << 20;
const IMAGE_BYTES: u64 = (MAX_VIEWPORT_WIDTH as u64 * 4) * MAX_VIEWPORT_HEIGHT as u64;
const FRAME_BYTES: u64 = std::mem::size_of::<Frame>() as u64;

#[derive(Clone, Copy)]
enum Access {
    Uniform,
    Read,
    ReadWrite,
}

const LAYOUT_BINDINGS: &[(u32, Access)] =
    &[(0, Access::Uniform), (1, Access::Read), (2, Access::Read), (3, Access::ReadWrite), (4, Access::ReadWrite), (5, Access::ReadWrite)];
const EMIT_BINDINGS: &[(u32, Access)] =
    &[(0, Access::Uniform), (1, Access::Read), (3, Access::Read), (4, Access::Read), (5, Access::Read), (6, Access::ReadWrite)];
const BIN_BINDINGS: &[(u32, Access)] =
    &[(0, Access::Uniform), (6, Access::Read), (7, Access::ReadWrite), (8, Access::ReadWrite), (9, Access::ReadWrite), (10, Access::ReadWrite)];
const CHECK_BINDINGS: &[(u32, Access)] =
    &[(0, Access::Uniform), (1, Access::Read), (3, Access::Read), (5, Access::Read), (12, Access::ReadWrite), (13, Access::ReadWrite)];
const HIT_BINDINGS: &[(u32, Access)] = &[
    (0, Access::Uniform),
    (1, Access::Read),
    (3, Access::Read),
    (4, Access::Read),
    (5, Access::Read),
    (14, Access::Read),
    (15, Access::ReadWrite),
    (16, Access::ReadWrite),
    (17, Access::ReadWrite),
];
const RASTER_BINDINGS: &[(u32, Access)] =
    &[(0, Access::Uniform), (6, Access::Read), (7, Access::Read), (8, Access::Read), (9, Access::Read), (11, Access::Read)];

pub const BUFFER_CONTRACT: &[(u32, &str, u64)] = &[
    (0, "frame", FRAME_BYTES),
    (1, "nodes", MAX_NODES as u64 * 84),
    (2, "track_lists", MAX_TRACK_LISTS as u64 * MAX_GRID_TRACKS as u64 * 4),
    (3, "rects", MAX_NODES as u64 * 16),
    (4, "clips", MAX_NODES as u64 * 16),
    (5, "node_status", MAX_NODES as u64 * 4),
    (6, "prims", MAX_PRIMS as u64 * 64),
    (7, "tile_counts", MAX_TILES as u64 * 4),
    (8, "tile_overflow", MAX_TILES as u64 * 4),
    (9, "tile_entries", MAX_TILE_ENTRIES as u64 * 4),
    (10, "bin_summary", 16),
    (11, "text_words", MAX_TEXT_WORDS as u64 * 4),
    (12, "check_masks", MAX_NODES as u64 * 4),
    (13, "check_counts", CHECK_COUNTS_LEN as u64 * 4),
    (14, "inputs", MAX_INPUT_EVENTS as u64 * 16),
    (15, "hit_targets", MAX_INPUT_EVENTS as u64 * 4),
    (16, "ui_events", MAX_INPUT_EVENTS as u64 * 16),
    (17, "hit_state", 16),
];

#[derive(Clone, Copy, Debug, Default)]
pub struct PassTimes {
    pub upload: Duration,
    pub layout: Duration,
    pub emit: Duration,
    pub bin: Duration,
    pub check: Duration,
    pub hit: Duration,
    pub raster: Duration,
    pub readback: Duration,
}

pub struct Image {
    pub width: u32,
    pub height: u32,
    pub rgba: Vec<u8>,
}

struct Pass {
    group: wgpu::BindGroup,
    pipelines: Vec<wgpu::ComputePipeline>,
}

pub struct Gpu {
    pub adapter_name: String,
    device: wgpu::Device,
    queue: wgpu::Queue,
    buffers: Vec<wgpu::Buffer>,
    layout: Pass,
    emit: Pass,
    bin: Pass,
    check: Pass,
    hit: Pass,
    raster_group: wgpu::BindGroup,
    raster_pipeline: wgpu::RenderPipeline,
    readback: wgpu::Buffer,
    image_readback: wgpu::Buffer,
    target: wgpu::Texture,
    target_view: wgpu::TextureView,
}

pub fn shader_source(dir: &Path, files: &[&str]) -> String {
    files.iter().map(|file| std::fs::read_to_string(dir.join(file)).expect(file)).collect::<Vec<_>>().join("\n")
}

pub fn require_lavapipe_environment() -> Result<(), String> {
    match std::env::var("VK_ICD_FILENAMES") {
        Ok(value) if is_lavapipe_icd(&value) => Ok(()),
        other => Err(format!(
            "refusing to run: VK_ICD_FILENAMES must be the lavapipe ICD {LAVAPIPE_ICD_DIR}{LAVAPIPE_ICD_PREFIX}*.json, found {other:?}"
        )),
    }
}

fn is_lavapipe_icd(value: &str) -> bool {
    value
        .strip_prefix(LAVAPIPE_ICD_DIR)
        .is_some_and(|name| name.starts_with(LAVAPIPE_ICD_PREFIX) && name.ends_with(".json") && !name.contains('/'))
}

fn pick_lavapipe(instance: &wgpu::Instance) -> Result<wgpu::Adapter, String> {
    let adapters = pollster::block_on(instance.enumerate_adapters(wgpu::Backends::VULKAN));
    let names: Vec<String> = adapters.iter().map(|adapter| adapter.get_info().name).collect();
    adapters
        .into_iter()
        .find(|adapter| adapter.get_info().name.contains("llvmpipe"))
        .ok_or_else(|| format!("refusing to run: no llvmpipe adapter among {names:?}"))
}

fn layout_entry(binding: u32, access: Access, visibility: wgpu::ShaderStages) -> wgpu::BindGroupLayoutEntry {
    let ty = match access {
        Access::Uniform => wgpu::BindingType::Buffer {
            ty: wgpu::BufferBindingType::Uniform,
            has_dynamic_offset: false,
            min_binding_size: None,
        },
        Access::Read | Access::ReadWrite => wgpu::BindingType::Buffer {
            ty: wgpu::BufferBindingType::Storage { read_only: matches!(access, Access::Read) },
            has_dynamic_offset: false,
            min_binding_size: None,
        },
    };
    wgpu::BindGroupLayoutEntry { binding, visibility, ty, count: None }
}

impl Gpu {
    pub fn new(shader_dir: &Path) -> Result<Gpu, String> {
        require_lavapipe_environment()?;
        let mut descriptor = wgpu::InstanceDescriptor::new_without_display_handle();
        descriptor.backends = wgpu::Backends::VULKAN;
        let instance = wgpu::Instance::new(descriptor);
        let adapter = pick_lavapipe(&instance)?;
        let adapter_name = adapter.get_info().name;
        if !adapter_name.contains("llvmpipe") {
            return Err(format!("refusing to run on {adapter_name}"));
        }
        let (device, queue) = pollster::block_on(adapter.request_device(&wgpu::DeviceDescriptor {
            label: Some("simple-ui"),
            required_limits: adapter.limits(),
            ..Default::default()
        }))
        .map_err(|error| error.to_string())?;
        let buffers = BUFFER_CONTRACT
            .iter()
            .map(|&(binding, name, size)| {
                let usage = if binding == 0 {
                    wgpu::BufferUsages::UNIFORM | wgpu::BufferUsages::COPY_DST
                } else {
                    wgpu::BufferUsages::STORAGE | wgpu::BufferUsages::COPY_DST | wgpu::BufferUsages::COPY_SRC
                };
                device.create_buffer(&wgpu::BufferDescriptor { label: Some(name), size, usage, mapped_at_creation: false })
            })
            .collect::<Vec<_>>();
        let readback = device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("readback"),
            size: READBACK_BYTES,
            usage: wgpu::BufferUsages::MAP_READ | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let image_readback = device.create_buffer(&wgpu::BufferDescriptor {
            label: Some("image readback"),
            size: IMAGE_BYTES,
            usage: wgpu::BufferUsages::MAP_READ | wgpu::BufferUsages::COPY_DST,
            mapped_at_creation: false,
        });
        let compute_pass = |file: &str, bindings: &[(u32, Access)], entries: &[&str]| -> Pass {
            let source = shader_source(shader_dir, &["common.wgsl", file]);
            let module = device.create_shader_module(wgpu::ShaderModuleDescriptor {
                label: Some(file),
                source: wgpu::ShaderSource::Wgsl(source.into()),
            });
            let (group_layout, group) = bind_group(&device, &buffers, bindings, wgpu::ShaderStages::COMPUTE);
            let pipeline_layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
                label: Some(file),
                bind_group_layouts: &[Some(&group_layout)],
                immediate_size: 0,
            });
            let pipelines = entries
                .iter()
                .map(|entry| {
                    device.create_compute_pipeline(&wgpu::ComputePipelineDescriptor {
                        label: Some(entry),
                        layout: Some(&pipeline_layout),
                        module: &module,
                        entry_point: Some(entry),
                        compilation_options: Default::default(),
                        cache: None,
                    })
                })
                .collect();
            Pass { group, pipelines }
        };
        let layout = compute_pass("layout.wgsl", LAYOUT_BINDINGS, &["layout_nodes"]);
        let emit = compute_pass("emit.wgsl", EMIT_BINDINGS, &["emit_prims"]);
        let bin = compute_pass("bin.wgsl", BIN_BINDINGS, &["bin_tiles", "summarise_bins"]);
        let check = compute_pass("check.wgsl", CHECK_BINDINGS, &["check_nodes", "summarise_checks"]);
        let hit = compute_pass("hit.wgsl", HIT_BINDINGS, &["find_targets", "fold_events"]);
        let (raster_layout, raster_group) = bind_group(&device, &buffers, RASTER_BINDINGS, wgpu::ShaderStages::FRAGMENT);
        let raster_pipeline = raster_pipeline(&device, shader_dir, &raster_layout);
        let target = render_target(&device);
        let target_view = target.create_view(&Default::default());
        Ok(Gpu {
            adapter_name,
            device,
            queue,
            buffers,
            layout,
            emit,
            bin,
            check,
            hit,
            raster_group,
            raster_pipeline,
            readback,
            image_readback,
            target,
            target_view,
        })
    }

    fn buffer(&self, binding: u32) -> &wgpu::Buffer {
        &self.buffers[binding as usize]
    }

    fn upload(&self, scene: &Scene) {
        let frame = scene.frame();
        assert!(frame.node_count <= MAX_NODES && frame.text_bytes <= MAX_TEXT_BYTES && frame.input_count <= MAX_INPUT_EVENTS);
        assert!(scene.track_lists.len() <= MAX_TRACK_LISTS as usize);
        self.queue.write_buffer(self.buffer(0), 0, bytemuck::bytes_of(&frame));
        if !scene.nodes.is_empty() {
            self.queue.write_buffer(self.buffer(1), 0, bytemuck::cast_slice(&scene.nodes));
        }
        let mut track_lists = vec![[0u32; MAX_GRID_TRACKS as usize]; MAX_TRACK_LISTS as usize];
        track_lists[..scene.track_lists.len()].copy_from_slice(&scene.track_lists);
        self.queue.write_buffer(self.buffer(2), 0, bytemuck::cast_slice(&track_lists));
        let words = scene.text_words();
        if !words.is_empty() {
            self.queue.write_buffer(self.buffer(11), 0, bytemuck::cast_slice(&words));
        }
        if !scene.inputs.is_empty() {
            self.queue.write_buffer(self.buffer(14), 0, bytemuck::cast_slice(&scene.inputs));
        }
        self.queue.write_buffer(self.buffer(17), 0, bytemuck::bytes_of(&scene.hit_state));
    }

    fn submit_and_wait(&self, encoder: wgpu::CommandEncoder) {
        self.queue.submit([encoder.finish()]);
        self.device.poll(wgpu::PollType::wait_indefinitely()).expect("poll");
    }

    fn encoder(&self) -> wgpu::CommandEncoder {
        self.device.create_command_encoder(&wgpu::CommandEncoderDescriptor { label: None })
    }

    fn encode_compute(encoder: &mut wgpu::CommandEncoder, pass: &Pass, counts: &[u32]) {
        let mut compute = encoder.begin_compute_pass(&wgpu::ComputePassDescriptor { label: None, timestamp_writes: None });
        compute.set_bind_group(0, &pass.group, &[]);
        for (pipeline, &workgroups) in pass.pipelines.iter().zip(counts) {
            if workgroups == 0 {
                continue;
            }
            compute.set_pipeline(pipeline);
            compute.dispatch_workgroups(workgroups, 1, 1);
        }
    }

    fn encode_raster(&self, encoder: &mut wgpu::CommandEncoder, width: u32, height: u32) {
        let view = &self.target_view;
        let mut render = encoder.begin_render_pass(&wgpu::RenderPassDescriptor {
            label: Some("raster"),
            color_attachments: &[Some(wgpu::RenderPassColorAttachment {
                view,
                depth_slice: None,
                resolve_target: None,
                ops: wgpu::Operations { load: wgpu::LoadOp::Clear(wgpu::Color::BLACK), store: wgpu::StoreOp::Store },
            })],
            depth_stencil_attachment: None,
            timestamp_writes: None,
            occlusion_query_set: None,
            multiview_mask: None,
        });
        render.set_viewport(0.0, 0.0, width as f32, height as f32, 0.0, 1.0);
        render.set_scissor_rect(0, 0, width, height);
        render.set_pipeline(&self.raster_pipeline);
        render.set_bind_group(0, &self.raster_group, &[]);
        render.draw(0..3, 0..1);
    }

    pub fn run(&self, scene: &Scene, render: bool, timed: bool) -> (FrameOutputs, Option<Image>, PassTimes) {
        let mut times = PassTimes::default();
        let frame = scene.frame();
        let node_groups = frame.node_count.div_ceil(WORKGROUP_SIZE);
        let tile_count = frame.viewport_width.div_ceil(TILE_SIZE_PX) * frame.viewport_height.div_ceil(TILE_SIZE_PX);
        let input_groups = frame.input_count.div_ceil(WORKGROUP_SIZE);
        let started = Instant::now();
        self.upload(scene);
        if timed {
            self.submit_and_wait(self.encoder());
        }
        times.upload = started.elapsed();
        let mut encoder = self.encoder();
        let steps: [(&Pass, Vec<u32>, usize); 5] = [
            (&self.layout, vec![node_groups], 0),
            (&self.emit, vec![node_groups], 1),
            (&self.bin, vec![tile_count.div_ceil(WORKGROUP_SIZE), 1], 2),
            (&self.check, vec![node_groups, 1], 3),
            (&self.hit, vec![input_groups, 1], 4),
        ];
        for (pass, counts, slot) in steps.iter() {
            let pass_started = Instant::now();
            Self::encode_compute(&mut encoder, pass, counts);
            if timed {
                self.submit_and_wait(std::mem::replace(&mut encoder, self.encoder()));
                let elapsed = pass_started.elapsed();
                *[&mut times.layout, &mut times.emit, &mut times.bin, &mut times.check, &mut times.hit][*slot] = elapsed;
            }
        }
        if render {
            let pass_started = Instant::now();
            self.encode_raster(&mut encoder, frame.viewport_width, frame.viewport_height);
            if timed {
                self.submit_and_wait(std::mem::replace(&mut encoder, self.encoder()));
                times.raster = pass_started.elapsed();
            }
        }
        let readback_started = Instant::now();
        let plan = self.encode_readback(&mut encoder, scene, tile_count);
        if render {
            self.encode_image_readback(&mut encoder, frame.viewport_width, frame.viewport_height);
        }
        self.submit_and_wait(encoder);
        let outputs = self.read_outputs(&plan);
        let image = render.then(|| self.read_image(frame.viewport_width, frame.viewport_height));
        times.readback = readback_started.elapsed();
        (outputs, image, times)
    }

    fn encode_readback(&self, encoder: &mut wgpu::CommandEncoder, scene: &Scene, tile_count: u32) -> Vec<(u32, u64, u64)> {
        let frame = scene.frame();
        let nodes = frame.node_count as u64;
        let inputs = frame.input_count as u64;
        let tiles = tile_count as u64;
        let sizes = [
            (3, nodes * 16),
            (4, nodes * 16),
            (5, nodes * 4),
            (6, nodes * PRIMS_PER_NODE as u64 * 64),
            (7, tiles * 4),
            (8, tiles * 4),
            (9, tiles * TILE_LIST_CAP as u64 * 4),
            (10, 16),
            (12, nodes * 4),
            (13, CHECK_COUNTS_LEN as u64 * 4),
            (15, inputs * 4),
            (16, inputs * 16),
            (17, 16),
        ];
        let mut offset = 0;
        let mut plan = Vec::new();
        for (binding, size) in sizes {
            if size > 0 {
                encoder.copy_buffer_to_buffer(self.buffer(binding), 0, &self.readback, offset, size);
            }
            plan.push((binding, offset, size));
            offset += size.div_ceil(8) * 8;
        }
        assert!(offset <= READBACK_BYTES);
        plan
    }

    fn read_outputs(&self, plan: &[(u32, u64, u64)]) -> FrameOutputs {
        let bytes = map_bytes(&self.device, &self.readback);
        let section = |binding: u32| {
            let &(_, offset, size) = plan.iter().find(|entry| entry.0 == binding).unwrap();
            &bytes[offset as usize..(offset + size) as usize]
        };
        let words = |binding: u32| bytemuck::pod_collect_to_vec::<u8, u32>(section(binding));
        let outputs = FrameOutputs {
            rects: bytemuck::pod_collect_to_vec(section(3)),
            clips: bytemuck::pod_collect_to_vec(section(4)),
            node_status: words(5),
            prims: bytemuck::pod_collect_to_vec(section(6)),
            tile_counts: words(7),
            tile_overflow: words(8),
            tile_entries: words(9),
            bin_summary: bytemuck::pod_read_unaligned(section(10)),
            check_masks: words(12),
            check_counts: words(13),
            hit_targets: words(15),
            ui_events: bytemuck::pod_collect_to_vec(section(16)),
            hit_state: bytemuck::pod_read_unaligned(section(17)),
        };
        drop(bytes);
        self.readback.unmap();
        outputs
    }

    fn encode_image_readback(&self, encoder: &mut wgpu::CommandEncoder, width: u32, height: u32) {
        encoder.copy_texture_to_buffer(
            self.target.as_image_copy(),
            wgpu::TexelCopyBufferInfo {
                buffer: &self.image_readback,
                layout: wgpu::TexelCopyBufferLayout {
                    offset: 0,
                    bytes_per_row: Some(padded_row_bytes(width)),
                    rows_per_image: Some(height),
                },
            },
            wgpu::Extent3d { width, height, depth_or_array_layers: 1 },
        );
    }

    fn read_image(&self, width: u32, height: u32) -> Image {
        let bytes = map_bytes(&self.device, &self.image_readback);
        let row = padded_row_bytes(width) as usize;
        let mut rgba = Vec::with_capacity((width * height * 4) as usize);
        for y in 0..height as usize {
            rgba.extend_from_slice(&bytes[y * row..y * row + width as usize * 4]);
        }
        drop(bytes);
        self.image_readback.unmap();
        Image { width, height, rgba }
    }
}

fn render_target(device: &wgpu::Device) -> wgpu::Texture {
    device.create_texture(&wgpu::TextureDescriptor {
        label: Some("frame"),
        size: wgpu::Extent3d { width: MAX_VIEWPORT_WIDTH, height: MAX_VIEWPORT_HEIGHT, depth_or_array_layers: 1 },
        mip_level_count: 1,
        sample_count: 1,
        dimension: wgpu::TextureDimension::D2,
        format: wgpu::TextureFormat::Rgba8Unorm,
        usage: wgpu::TextureUsages::RENDER_ATTACHMENT | wgpu::TextureUsages::COPY_SRC,
        view_formats: &[],
        texture_binding_view_dimension: None,
    })
}

fn padded_row_bytes(width: u32) -> u32 {
    (width * 4).div_ceil(wgpu::COPY_BYTES_PER_ROW_ALIGNMENT) * wgpu::COPY_BYTES_PER_ROW_ALIGNMENT
}

fn map_bytes(device: &wgpu::Device, buffer: &wgpu::Buffer) -> wgpu::BufferView {
    let slice = buffer.slice(..);
    slice.map_async(wgpu::MapMode::Read, |result| result.expect("map"));
    device.poll(wgpu::PollType::wait_indefinitely()).expect("poll");
    slice.get_mapped_range().expect("mapped range")
}

fn bind_group(
    device: &wgpu::Device,
    buffers: &[wgpu::Buffer],
    bindings: &[(u32, Access)],
    visibility: wgpu::ShaderStages,
) -> (wgpu::BindGroupLayout, wgpu::BindGroup) {
    let entries: Vec<_> = bindings.iter().map(|&(binding, access)| layout_entry(binding, access, visibility)).collect();
    let layout = device.create_bind_group_layout(&wgpu::BindGroupLayoutDescriptor { label: None, entries: &entries });
    let group_entries: Vec<_> = bindings
        .iter()
        .map(|&(binding, _)| wgpu::BindGroupEntry { binding, resource: buffers[binding as usize].as_entire_binding() })
        .collect();
    let group = device.create_bind_group(&wgpu::BindGroupDescriptor { label: None, layout: &layout, entries: &group_entries });
    (layout, group)
}

fn raster_pipeline(device: &wgpu::Device, shader_dir: &Path, group_layout: &wgpu::BindGroupLayout) -> wgpu::RenderPipeline {
    let source = shader_source(shader_dir, &["common.wgsl", "font.wgsl", "raster.wgsl"]);
    let module = device.create_shader_module(wgpu::ShaderModuleDescriptor {
        label: Some("raster.wgsl"),
        source: wgpu::ShaderSource::Wgsl(source.into()),
    });
    let layout = device.create_pipeline_layout(&wgpu::PipelineLayoutDescriptor {
        label: Some("raster"),
        bind_group_layouts: &[Some(group_layout)],
        immediate_size: 0,
    });
    device.create_render_pipeline(&wgpu::RenderPipelineDescriptor {
        label: Some("raster"),
        layout: Some(&layout),
        vertex: wgpu::VertexState {
            module: &module,
            entry_point: Some("fullscreen_vertex"),
            compilation_options: Default::default(),
            buffers: &[],
        },
        primitive: wgpu::PrimitiveState::default(),
        depth_stencil: None,
        multisample: wgpu::MultisampleState::default(),
        fragment: Some(wgpu::FragmentState {
            module: &module,
            entry_point: Some("shade_pixel"),
            compilation_options: Default::default(),
            targets: &[Some(wgpu::ColorTargetState {
                format: wgpu::TextureFormat::Rgba8Unorm,
                blend: None,
                write_mask: wgpu::ColorWrites::ALL,
            })],
        }),
        multiview_mask: None,
        cache: None,
    })
}
