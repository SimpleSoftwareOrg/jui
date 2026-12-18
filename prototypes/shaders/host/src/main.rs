mod contract;
mod gpu;
mod reference;
mod scene;

use contract::*;
use gpu::{Gpu, Image, PassTimes};
use reference::{Reference, node_centre};
use scene::{DemoIds, Rng, Scene};
use std::path::{Path, PathBuf};
use std::process::ExitCode;
use std::time::{Duration, Instant};

struct Context {
    shader_dir: PathBuf,
    out_dir: PathBuf,
    contrast: Vec<u32>,
    gpu: Gpu,
    failures: Vec<String>,
}

impl Context {
    fn expect(&mut self, condition: bool, message: impl Into<String>) {
        if !condition {
            let message = message.into();
            println!("    FAIL {message}");
            self.failures.push(message);
        }
    }

    fn reference(&self, scene: &Scene) -> FrameOutputs {
        Reference::run(scene, &self.contrast)
    }
}

fn first_difference<T: PartialEq + std::fmt::Debug>(name: &str, gpu: &[T], cpu: &[T]) -> Option<String> {
    if gpu.len() != cpu.len() {
        return Some(format!("{name}: length gpu {} cpu {}", gpu.len(), cpu.len()));
    }
    let index = gpu.iter().zip(cpu).position(|(a, b)| a != b)?;
    Some(format!("{name}[{index}]: gpu {:?} cpu {:?}", gpu[index], cpu[index]))
}

fn compare_outputs(gpu: &FrameOutputs, cpu: &FrameOutputs) -> Result<(), String> {
    let differences = [
        first_difference("rects", &gpu.rects, &cpu.rects),
        first_difference("clips", &gpu.clips, &cpu.clips),
        first_difference("node_status", &gpu.node_status, &cpu.node_status),
        first_difference("prims", &gpu.prims, &cpu.prims),
        first_difference("tile_counts", &gpu.tile_counts, &cpu.tile_counts),
        first_difference("tile_overflow", &gpu.tile_overflow, &cpu.tile_overflow),
        first_difference("tile_entries", &gpu.tile_entries, &cpu.tile_entries),
        first_difference("bin_summary", &[gpu.bin_summary], &[cpu.bin_summary]),
        first_difference("check_masks", &gpu.check_masks, &cpu.check_masks),
        first_difference("check_counts", &gpu.check_counts, &cpu.check_counts),
        first_difference("hit_targets", &gpu.hit_targets, &cpu.hit_targets),
        first_difference("ui_events", &gpu.ui_events, &cpu.ui_events),
        first_difference("hit_state", &[gpu.hit_state], &[cpu.hit_state]),
    ];
    match differences.into_iter().flatten().next() {
        Some(difference) => Err(difference),
        None => Ok(()),
    }
}

fn write_png(path: &Path, image: &Image) {
    let file = std::fs::File::create(path).expect("create png");
    let mut encoder = png::Encoder::new(std::io::BufWriter::new(file), image.width, image.height);
    encoder.set_color(png::ColorType::Rgba);
    encoder.set_depth(png::BitDepth::Eight);
    let mut writer = encoder.write_header().expect("png header");
    writer.write_image_data(&image.rgba).expect("png data");
}

fn input(kind: u32, point: (i32, i32)) -> InputEvent {
    InputEvent { kind, x: point.0, y: point.1, key: 0 }
}

fn key(code: u32) -> InputEvent {
    InputEvent { kind: INPUT_KEY, x: 0, y: 0, key: code }
}

fn fraction_point(rect: Rect, numerator: i32, denominator: i32) -> (i32, i32) {
    (rect[0] + (rect[2] - rect[0]) * numerator / denominator, (rect[1] + rect[3]) / 2)
}

fn scripted_inputs(rects: &[Rect], ids: &DemoIds) -> (Vec<InputEvent>, Vec<u32>) {
    let centre = |node: u32| node_centre(rects[node as usize]);
    let product = ids.product_buttons[0];
    let note = rects[ids.note_field as usize];
    let note_char_five = (note[0] + TEXT_INSET_PX + 5 * FONT_ADVANCE_PX + 2, (note[1] + note[3]) / 2);
    let slider = rects[ids.slider as usize];
    let script = vec![
        (input(INPUT_POINTER_MOVE, centre(product)), UI_HOVER),
        (input(INPUT_POINTER_MOVE, centre(product)), UI_NONE),
        (input(INPUT_POINTER_DOWN, centre(product)), UI_PRESS),
        (input(INPUT_POINTER_UP, centre(product)), UI_ACTIVATE),
        (input(INPUT_POINTER_DOWN, centre(ids.product_buttons[3])), UI_PRESS),
        (input(INPUT_POINTER_MOVE, centre(ids.category_buttons[2])), UI_NONE),
        (input(INPUT_POINTER_UP, centre(ids.category_buttons[2])), UI_CANCEL),
        (input(INPUT_POINTER_DOWN, centre(ids.disabled_product)), UI_NONE),
        (input(INPUT_POINTER_UP, centre(ids.disabled_product)), UI_NONE),
        (input(INPUT_POINTER_DOWN, fraction_point(slider, 1, 4)), UI_DRAG_VALUE),
        (input(INPUT_POINTER_MOVE, fraction_point(slider, 3, 4)), UI_DRAG_VALUE),
        (input(INPUT_POINTER_MOVE, (slider[2] + 300, slider[1])), UI_DRAG_VALUE),
        (input(INPUT_POINTER_UP, (slider[2] + 300, slider[1])), UI_CANCEL),
        (input(INPUT_POINTER_DOWN, fraction_point(slider, 1, 2)), UI_DRAG_VALUE),
        (input(INPUT_POINTER_UP, fraction_point(slider, 1, 2)), UI_ACTIVATE),
        (input(INPUT_POINTER_DOWN, centre(ids.toggle)), UI_PRESS),
        (input(INPUT_POINTER_UP, centre(ids.toggle)), UI_ACTIVATE),
        (input(INPUT_POINTER_DOWN, centre(ids.checkbox)), UI_PRESS),
        (input(INPUT_POINTER_UP, centre(ids.checkbox)), UI_ACTIVATE),
        (input(INPUT_POINTER_DOWN, note_char_five), UI_FOCUS),
        (input(INPUT_POINTER_UP, note_char_five), UI_ACTIVATE),
        (key(u32::from(b'a')), UI_KEY),
        (key(u32::from(b'b')), UI_KEY),
        (input(INPUT_POINTER_DOWN, centre(ids.order_rows[2])), UI_PRESS),
        (input(INPUT_POINTER_UP, centre(ids.order_rows[2])), UI_ACTIVATE),
        (input(INPUT_POINTER_MOVE, centre(ids.pay_button)), UI_HOVER),
        (input(INPUT_POINTER_DOWN, centre(ids.pay_button)), UI_PRESS),
        (input(INPUT_POINTER_UP, centre(ids.pay_button)), UI_ACTIVATE),
        (key(13), UI_KEY),
        (input(INPUT_POINTER_MOVE, (4, 4)), UI_HOVER),
        (input(INPUT_POINTER_DOWN, (4, 4)), UI_NONE),
        (key(13), UI_NONE),
        (InputEvent::default(), UI_NONE),
    ];
    script.into_iter().unzip()
}

fn median(mut values: Vec<Duration>) -> Duration {
    values.sort();
    values[values.len() / 2]
}

fn median_times(samples: &[PassTimes]) -> PassTimes {
    let pick = |field: fn(&PassTimes) -> Duration| median(samples.iter().map(field).collect());
    PassTimes {
        upload: pick(|t| t.upload),
        layout: pick(|t| t.layout),
        emit: pick(|t| t.emit),
        bin: pick(|t| t.bin),
        check: pick(|t| t.check),
        hit: pick(|t| t.hit),
        raster: pick(|t| t.raster),
        readback: pick(|t| t.readback),
    }
}

fn millis(duration: Duration) -> String {
    format!("{:.3} ms", duration.as_secs_f64() * 1000.0)
}

fn print_times(times: &PassTimes) {
    for (name, value) in [
        ("upload", times.upload),
        ("layout", times.layout),
        ("emit", times.emit),
        ("bin+summary", times.bin),
        ("check+summary", times.check),
        ("hit targets+fold", times.hit),
        ("raster 1280x800", times.raster),
        ("readback", times.readback),
    ] {
        println!("      {name:<18} {}", millis(value));
    }
}

const KIND_NAMES: [&str; 12] =
    ["surface", "label", "button", "toggle", "checkbox", "slider", "progress", "text_field", "list_row", "divider", "badge", "icon"];

fn check_report(outputs: &FrameOutputs, scene: &Scene) -> Vec<String> {
    (0..CHECK_KIND_COUNT)
        .filter(|&bit| outputs.check_counts[bit as usize] > 0)
        .map(|bit| {
            let nodes: Vec<String> = (0..outputs.check_masks.len())
                .filter(|&index| outputs.check_masks[index] >> bit & 1 == 1)
                .take(5)
                .map(|index| format!("#{index} {}", KIND_NAMES.get(scene.nodes[index].kind as usize).unwrap_or(&"?")))
                .collect();
            format!("{:<16} {:>3} nodes, e.g. {}", CHECK_NAMES[bit as usize], outputs.check_counts[bit as usize], nodes.join(", "))
        })
        .collect()
}

fn test_contract(context: &mut Context) {
    println!("[contract] host constants vs common.wgsl, contrast table, font metrics");
    let common = std::fs::read_to_string(context.shader_dir.join("common.wgsl")).unwrap();
    let verified = verify_contract(&common);
    context.expect(verified.is_ok(), format!("contract: {verified:?}"));
    let mut worst = 0i64;
    let mut verdict_mismatches = 0;
    for text in 0..PALETTE_SIZE {
        for background in 0..PALETTE_SIZE {
            let exact = contrast_ratio(PALETTE_RGB[text as usize], PALETTE_RGB[background as usize]) * 100.0;
            let table = context.contrast[(text * PALETTE_SIZE + background) as usize];
            worst = worst.max((table as i64 - exact.floor() as i64).abs());
            if (exact >= CONTRAST_MIN_X100 as f64) != (table >= CONTRAST_MIN_X100) {
                verdict_mismatches += 1;
            }
        }
    }
    context.expect(worst == 0 && verdict_mismatches == 0, format!("contrast table off by {worst}, {verdict_mismatches} verdicts"));
    let font = std::fs::read_to_string(context.shader_dir.join("font.wgsl")).unwrap();
    let font_constants = wgsl_constants(&font);
    context.expect(
        font_constants["FONT_ATLAS_CELL_WIDTH"] == [FONT_ADVANCE_PX as i64]
            && font_constants["FONT_ATLAS_CELL_HEIGHT"] == [FONT_LINE_PX as i64],
        "font atlas cell must equal FONT_ADVANCE_PX x FONT_LINE_PX",
    );
    println!("    {} constants match, contrast table exact over {} pairs", verified.unwrap_or(0), PALETTE_SIZE * PALETTE_SIZE);
}

fn demo_with_inputs(contrast: &[u32]) -> (Scene, DemoIds, Vec<u32>) {
    let (mut scene, ids) = scene::demo_scene(1280, 800);
    let rects = Reference::run(&scene, contrast).rects;
    let (inputs, expected) = scripted_inputs(&rects, &ids);
    scene.inputs = inputs;
    (scene, ids, expected)
}

fn test_demo(context: &mut Context) {
    println!("[demo] 1280x800 point-of-sale screen, GPU vs CPU reference, timings, out/frame.png");
    let (scene, _, expected) = demo_with_inputs(&context.contrast);
    let cpu = context.reference(&scene);
    let mut samples = Vec::new();
    let mut last = None;
    for _ in 0..7 {
        let (gpu, image, times) = context.gpu.run(&scene, true, true);
        samples.push(times);
        last = Some((gpu, image.unwrap()));
    }
    let (gpu, image) = last.unwrap();
    let compared = compare_outputs(&gpu, &cpu);
    context.expect(compared.is_ok(), format!("demo gpu != cpu: {compared:?}"));
    context.expect(gpu.check_counts.iter().all(|&count| count == 0), format!("demo must be clean: {:?}", check_report(&gpu, &scene)));
    context.expect(gpu.node_status.iter().all(|&status| status == NODE_VALID), "demo nodes all valid");
    context.expect(gpu.bin_summary.overflowed_tiles == 0, "demo has no overflowed tile");
    let kinds: Vec<u32> = gpu.ui_events.iter().map(|event| event.kind).collect();
    context.expect(kinds == expected, format!("scripted ui events {kinds:?} expected {expected:?}"));
    let (_, second_image, _) = context.gpu.run(&scene, true, false);
    context.expect(second_image.unwrap().rgba == image.rgba, "raster is deterministic run to run on one device");
    let batch_started = Instant::now();
    let (_, _, _) = context.gpu.run(&scene, true, false);
    let batched = batch_started.elapsed();
    write_png(&context.out_dir.join("frame.png"), &image);
    let used_prims = gpu.prims.iter().filter(|prim| prim.kind != PRIM_NONE).count();
    println!(
        "    nodes {}, prims {} used of {} slots, tiles {}, tile entries {}, longest tile list {}",
        scene.nodes.len(),
        used_prims,
        gpu.prims.len(),
        gpu.bin_summary.tile_count,
        gpu.bin_summary.total_entries,
        gpu.bin_summary.longest_list
    );
    println!("    {} input events -> {} ui events, all byte-equal to CPU: {}", scene.inputs.len(), gpu.ui_events.len(), compared.is_ok());
    println!("    median of 7 runs, each pass submitted and waited separately:");
    print_times(&median_times(&samples));
    println!("    whole frame in one submission (upload..readback incl. PNG-sized image copy): {}", millis(batched));
}

fn hatch_pixels(image: &Image, tile: u32) -> usize {
    let columns = image.width.div_ceil(TILE_SIZE_PX);
    let (x0, y0) = ((tile % columns) * TILE_SIZE_PX, (tile / columns) * TILE_SIZE_PX);
    let mut count = 0;
    for y in y0..(y0 + TILE_SIZE_PX).min(image.height) {
        for x in x0..(x0 + TILE_SIZE_PX).min(image.width) {
            let offset = ((y * image.width + x) * 4) as usize;
            let [red, green, blue] = [image.rgba[offset] as i32, image.rgba[offset + 1] as i32, image.rgba[offset + 2] as i32];
            if red > green + 60 && blue > green + 60 {
                count += 1;
            }
        }
    }
    count
}

fn test_defects(context: &mut Context) {
    println!("[defects] injected defects: bad order, cycle, depth, overflow, contrast, tap target, tokens -> out/frame_defects.png");
    let (scene, _, defects) = scene::defect_scene();
    let cpu = context.reference(&scene);
    let started = Instant::now();
    let (gpu, image, _) = context.gpu.run(&scene, true, false);
    let elapsed = started.elapsed();
    let image = image.unwrap();
    let compared = compare_outputs(&gpu, &cpu);
    context.expect(compared.is_ok(), format!("defect scene gpu != cpu: {compared:?}"));
    let status = |node: u32| gpu.node_status[node as usize];
    let mask = |node: u32| gpu.check_masks[node as usize];
    context.expect(status(defects.self_parent) == NODE_BAD_ORDER, "self parent is NODE_BAD_ORDER");
    context.expect(status(defects.cycle_first) == NODE_BAD_ORDER, "cycle forward edge is NODE_BAD_ORDER");
    context.expect(status(defects.cycle_second) == NODE_INVALID_ANCESTOR, "cycle member is NODE_INVALID_ANCESTOR");
    context.expect(status(defects.cycle_child) == NODE_INVALID_ANCESTOR, "cycle subtree is NODE_INVALID_ANCESTOR");
    context.expect(status(defects.bad_slot) == NODE_BAD_SLOT, "slot outside parent grid is NODE_BAD_SLOT");
    let first_too_deep = (MAX_DEPTH - 4) as usize;
    for (level, &node) in defects.deep_chain.iter().enumerate() {
        let expected = if level < first_too_deep { NODE_VALID } else { NODE_TOO_DEEP };
        context.expect(status(node) == expected, format!("deep chain level {level} status {} expected {expected}", status(node)));
    }
    context.expect(mask(defects.long_name) & CHECK_TEXT_OVERFLOW != 0, "long product name flags text-overflow");
    context.expect(mask(defects.faint_price) & CHECK_CONTRAST != 0, "faint price flags contrast");
    context.expect(mask(defects.small_category) & CHECK_TAP_TARGET != 0, "32 px category button flags tap-target");
    context.expect(mask(defects.off_scale_text) & CHECK_TOKEN != 0, "text size 7 flags token");
    context.expect(mask(defects.overlap_pair.0) & CHECK_SIBLING_OVERLAP != 0, "card under promo flags sibling-overlap");
    context.expect(mask(defects.overlap_pair.1) & CHECK_SIBLING_OVERLAP != 0, "promo flags sibling-overlap");
    context.expect(mask(defects.too_wide_row) & CHECK_OUTSIDE_PARENT != 0, "too-wide total flags outside-parent");
    context.expect(defects.stacked_badges.iter().all(|&badge| status(badge) == NODE_VALID), "stacked badges are valid nodes");
    context.expect(gpu.bin_summary.overflowed_tiles > 0, "stacked badges overflow at least one tile");
    let overflowed: Vec<u32> = (0..gpu.tile_overflow.len() as u32).filter(|&tile| gpu.tile_overflow[tile as usize] != 0).collect();
    let hatched = overflowed.iter().filter(|&&tile| hatch_pixels(&image, tile) > 0).count();
    context.expect(hatched == overflowed.len(), format!("hatch drawn in {hatched} of {} overflowed tiles", overflowed.len()));
    let (clean, _) = scene::demo_scene(1280, 800);
    let (_, clean_image, _) = context.gpu.run(&clean, true, false);
    let clean_image = clean_image.unwrap();
    let clean_hatch: usize = (0..gpu.bin_summary.tile_count).map(|tile| hatch_pixels(&clean_image, tile)).sum();
    context.expect(clean_hatch == 0, format!("clean frame has {clean_hatch} diagnostic pixels"));
    write_png(&context.out_dir.join("frame_defects.png"), &image);
    println!(
        "    nodes {}, invalid {}, overflowed tiles {} (hatched {}), longest list {} (cap {}), frame {}",
        scene.nodes.len(),
        gpu.node_status.iter().filter(|&&s| s != NODE_VALID).count(),
        gpu.bin_summary.overflowed_tiles,
        hatched,
        gpu.bin_summary.longest_list,
        TILE_LIST_CAP,
        millis(elapsed)
    );
    println!("    check report ({} failing nodes):", gpu.check_counts[CHECK_KIND_COUNT as usize]);
    for line in check_report(&gpu, &scene) {
        println!("      {line}");
    }
}

fn test_pathological_trees(context: &mut Context) {
    println!("[structure] every edge forward, 4096-node chain (depth cap), 4096-node flat scene at 2048x1280");
    let mut forward = Scene::new(640, 480);
    for index in 0..MAX_NODES {
        forward.nodes.push(scene::default_node(index + 1, KIND_BUTTON, scene::slot(0, 0)));
    }
    forward.nodes[0].parent = 0;
    let mut chain = Scene::new(640, 480);
    for index in 0..MAX_NODES {
        chain.nodes.push(scene::default_node(index.saturating_sub(1), KIND_SURFACE, scene::slot(0, 0)));
    }
    let mut flat = Scene::new(MAX_VIEWPORT_WIDTH, MAX_VIEWPORT_HEIGHT);
    flat.nodes.push(scene::default_node(0, KIND_SURFACE, scene::slot(0, 0)));
    flat.even_grid(0, 32, 32, 0, 0);
    for index in 1..MAX_NODES {
        let node = flat.add(0, KIND_BADGE, scene::slot(index % 32, (index / 32) % 32));
        flat.set(node, |n| n.fill_colour = COLOUR_PRIMARY);
    }
    let cases = [("forward edges", forward, 1usize), ("4096 chain", chain, MAX_DEPTH as usize), ("4096 flat", flat, MAX_NODES as usize)];
    for (name, scene, expected_valid) in cases {
        let started = Instant::now();
        let (gpu, _, _) = context.gpu.run(&scene, false, false);
        let elapsed = started.elapsed();
        let cpu = context.reference(&scene);
        let compared = compare_outputs(&gpu, &cpu);
        context.expect(compared.is_ok(), format!("{name}: gpu != cpu: {compared:?}"));
        let valid = gpu.node_status.iter().filter(|&&s| s == NODE_VALID).count();
        context.expect(valid == expected_valid, format!("{name}: {valid} valid nodes, expected {expected_valid}"));
        println!(
            "    {name:<14} valid {valid:>4} of {}, overflowed tiles {:>4}, gpu frame {}, equal to CPU: {}",
            scene.nodes.len(),
            gpu.bin_summary.overflowed_tiles,
            millis(elapsed),
            compared.is_ok()
        );
    }
}

fn test_replay(context: &mut Context) {
    println!("[replay] same inputs twice, on a rebuilt scene in a fresh GPU context, and folded in two batches");
    let (scene, _, _) = demo_with_inputs(&context.contrast);
    let (first, _, _) = context.gpu.run(&scene, false, false);
    let (second, _, _) = context.gpu.run(&scene, false, false);
    context.expect(first.ui_events == second.ui_events && first.hit_state == second.hit_state, "same run twice is identical");
    let (rebuilt, _, _) = demo_with_inputs(&context.contrast);
    context.expect(rebuilt == scene, "rebuilt scene is byte-identical");
    let fresh = Gpu::new(&context.shader_dir).expect("fresh gpu");
    let (third, _, _) = fresh.run(&rebuilt, false, false);
    drop(fresh);
    context.expect(first.ui_events == third.ui_events && first.hit_state == third.hit_state, "fresh context replay is identical");
    let cpu = context.reference(&scene);
    context.expect(first.ui_events == cpu.ui_events && first.hit_state == cpu.hit_state, "replay equals CPU reference");
    let split = scene.inputs.len() / 2;
    let mut head = scene.clone();
    head.inputs.truncate(split);
    let (head_out, _, _) = context.gpu.run(&head, false, false);
    let mut tail = scene.clone();
    tail.inputs = scene.inputs[split..].to_vec();
    tail.hit_state = head_out.hit_state;
    let (tail_out, _, _) = context.gpu.run(&tail, false, false);
    let mut joined: Vec<UiEvent> = head_out.ui_events.clone();
    joined.extend(tail_out.ui_events.iter().map(|event| UiEvent { input_index: event.input_index + split as u32, ..*event }));
    context.expect(joined == first.ui_events && tail_out.hit_state == first.hit_state, "two batches fold to the same events and state");
    println!(
        "    {} inputs -> {} ui event bytes, identical across 3 GPU runs (2 contexts), the CPU reference and a split fold; final state {:?}",
        scene.inputs.len(),
        std::mem::size_of_val(first.ui_events.as_slice()),
        first.hit_state
    );
}

fn test_width_sweep(context: &mut Context) {
    println!("[sweep] demo at every width 320..=1920 step 8, height 800: all compute outputs GPU vs CPU");
    let started = Instant::now();
    let mut widths = 0;
    let mut mismatches = 0;
    let mut clean_widths = Vec::new();
    for width in (320..=1920).step_by(8) {
        let (mut scene, ids) = scene::demo_scene(width, 800);
        let rects = Reference::run(&scene, &context.contrast).rects;
        scene.inputs = scripted_inputs(&rects, &ids).0;
        let (gpu, _, _) = context.gpu.run(&scene, false, false);
        let cpu = context.reference(&scene);
        if let Err(difference) = compare_outputs(&gpu, &cpu) {
            mismatches += 1;
            if mismatches <= 3 {
                println!("    width {width}: {difference}");
            }
        }
        if gpu.check_counts[CHECK_KIND_COUNT as usize] == 0 {
            clean_widths.push(width);
        }
        widths += 1;
    }
    context.expect(mismatches == 0, format!("width sweep: {mismatches} of {widths} widths differ"));
    let elapsed = started.elapsed();
    println!(
        "    {widths} widths, {mismatches} mismatches, {} total ({:.2} ms per width incl. CPU reference and readback)",
        millis(elapsed),
        elapsed.as_secs_f64() * 1000.0 / widths as f64
    );
    println!(
        "    demo passes every check at {} of {widths} widths, narrowest clean width {:?}",
        clean_widths.len(),
        clean_widths.first()
    );
}

fn test_fuzz(context: &mut Context, scenes: u64) {
    println!("[fuzz] {scenes} seeded random scenes (bad orders, slots, tokens, tracks, text ranges; random inputs and fold state)");
    let started = Instant::now();
    let mut mismatches = 0;
    let mut totals = [0usize; 6];
    let mut rendered = 0;
    for seed in 1..=scenes {
        let mut scene = scene::random_scene(seed);
        let mut rng = Rng::new(seed ^ 0x5eed);
        let rects = Reference::run(&scene, &context.contrast).rects;
        let count = rng.range(0, 96);
        scene.inputs = scene::random_inputs(&mut rng, &rects, scene.viewport_width, scene.viewport_height, count);
        scene.hit_state = scene::random_hit_state(&mut rng, scene.nodes.len() as u32);
        let render = seed % 10 == 0;
        let (gpu, image, _) = context.gpu.run(&scene, render, false);
        rendered += usize::from(image.is_some());
        let cpu = context.reference(&scene);
        if let Err(difference) = compare_outputs(&gpu, &cpu) {
            mismatches += 1;
            if mismatches <= 3 {
                println!("    seed {seed}: {difference}");
            }
        }
        totals[0] += scene.nodes.len();
        totals[1] += gpu.node_status.iter().filter(|&&s| s != NODE_VALID).count();
        totals[2] += gpu.bin_summary.overflowed_tiles as usize;
        totals[3] += scene.inputs.len();
        totals[4] += gpu.ui_events.iter().filter(|event| event.kind != UI_NONE).count();
        totals[5] += gpu.check_counts[CHECK_KIND_COUNT as usize] as usize;
    }
    context.expect(mismatches == 0, format!("fuzz: {mismatches} of {scenes} scenes differ"));
    println!(
        "    {scenes} scenes ({rendered} also rasterised), {mismatches} mismatches; {} nodes ({} invalid, {} with a check failure), {} overflowed tiles, {} inputs -> {} non-empty ui events; {}",
        totals[0],
        totals[1],
        totals[5],
        totals[2],
        totals[3],
        totals[4],
        millis(started.elapsed())
    );
}

fn main() -> ExitCode {
    let args: Vec<String> = std::env::args().collect();
    let shader_dir = PathBuf::from(args.get(1).cloned().unwrap_or_else(|| ".".into()));
    let out_dir = shader_dir.join("out");
    let fuzz_scenes: u64 = args.get(2).and_then(|value| value.parse().ok()).unwrap_or(1000);
    std::fs::create_dir_all(&out_dir).expect("out dir");
    let started = Instant::now();
    let gpu = match Gpu::new(&shader_dir) {
        Ok(gpu) => gpu,
        Err(error) => {
            eprintln!("{error}");
            return ExitCode::from(2);
        }
    };
    println!("adapter: {} (device + 9 pipelines ready in {})", gpu.adapter_name, millis(started.elapsed()));
    let common = std::fs::read_to_string(shader_dir.join("common.wgsl")).unwrap();
    let contrast = contrast_table(&common);
    let mut context = Context { shader_dir, out_dir, contrast, gpu, failures: Vec::new() };
    let tests: [(&str, Box<dyn Fn(&mut Context)>); 7] = [
        ("contract", Box::new(test_contract)),
        ("demo", Box::new(test_demo)),
        ("defects", Box::new(test_defects)),
        ("structure", Box::new(test_pathological_trees)),
        ("replay", Box::new(test_replay)),
        ("sweep", Box::new(test_width_sweep)),
        ("fuzz", Box::new(move |context: &mut Context| test_fuzz(context, fuzz_scenes))),
    ];
    for (name, test) in tests {
        let test_started = Instant::now();
        test(&mut context);
        println!("    ({name} took {})", millis(test_started.elapsed()));
    }
    println!("total {}", millis(started.elapsed()));
    if context.failures.is_empty() {
        println!("ALL TESTS PASSED");
        ExitCode::SUCCESS
    } else {
        println!("{} FAILURES", context.failures.len());
        ExitCode::FAILURE
    }
}
