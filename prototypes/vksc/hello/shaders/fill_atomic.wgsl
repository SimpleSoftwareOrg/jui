@group(0) @binding(0) var<storage, read_write> data: array<atomic<u32>>;

@compute @workgroup_size(64)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
    let i = id.x;
    atomicStore(&data[i], 0u);
    atomicAdd(&data[i], (i * 2654435761u) ^ 0xA5A5A5A5u);
}
