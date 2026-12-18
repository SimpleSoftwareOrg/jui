use crate::contract::*;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Scene {
    pub viewport_width: u32,
    pub viewport_height: u32,
    pub nodes: Vec<Node>,
    pub text: Vec<u8>,
    pub track_lists: Vec<TrackList>,
    pub inputs: Vec<InputEvent>,
    pub hit_state: HitState,
}

pub fn fixed(units: u32) -> u32 {
    units
}

pub fn fr(weight: u32) -> u32 {
    TRACK_FR_FLAG | weight
}

pub fn slot(column: u32, row: u32) -> [u32; 4] {
    [column, row, 1, 1]
}

pub fn span(column: u32, row: u32, column_span: u32, row_span: u32) -> [u32; 4] {
    [column, row, column_span, row_span]
}

pub fn default_node(parent: u32, kind: u32, place: [u32; 4]) -> Node {
    Node {
        parent,
        kind,
        column: place[0],
        row: place[1],
        column_span: place[2],
        row_span: place[3],
        grid_columns: 1,
        grid_rows: 1,
        column_tracks: NO_TRACK_LIST,
        row_tracks: NO_TRACK_LIST,
        fill_colour: COLOUR_NONE,
        border_colour: COLOUR_NONE,
        text_colour: COLOUR_TEXT,
        ..Node::default()
    }
}

impl Scene {
    pub fn new(viewport_width: u32, viewport_height: u32) -> Scene {
        Scene {
            viewport_width,
            viewport_height,
            nodes: Vec::new(),
            text: Vec::new(),
            track_lists: Vec::new(),
            inputs: Vec::new(),
            hit_state: HitState::initial(),
        }
    }

    pub fn frame(&self) -> Frame {
        Frame {
            viewport_width: self.viewport_width,
            viewport_height: self.viewport_height,
            node_count: self.nodes.len() as u32,
            text_bytes: self.text.len() as u32,
            input_count: self.inputs.len() as u32,
            reserved: [0; 3],
        }
    }

    pub fn add(&mut self, parent: u32, kind: u32, place: [u32; 4]) -> u32 {
        self.nodes.push(default_node(parent, kind, place));
        self.nodes.len() as u32 - 1
    }

    pub fn set(&mut self, index: u32, edit: impl FnOnce(&mut Node)) -> u32 {
        edit(&mut self.nodes[index as usize]);
        index
    }

    pub fn tracks(&mut self, entries: &[u32]) -> u32 {
        let mut list = [0u32; MAX_GRID_TRACKS as usize];
        list[..entries.len()].copy_from_slice(entries);
        self.track_lists.push(list);
        self.track_lists.len() as u32 - 1
    }

    pub fn grid(&mut self, index: u32, columns: &[u32], rows: &[u32], gap: u32, padding: u32) -> u32 {
        let column_tracks = self.tracks(columns);
        let row_tracks = self.tracks(rows);
        self.set(index, |node| {
            node.grid_columns = columns.len() as u32;
            node.grid_rows = rows.len() as u32;
            node.column_tracks = column_tracks;
            node.row_tracks = row_tracks;
            node.gap = gap;
            node.padding = padding;
        })
    }

    pub fn even_grid(&mut self, index: u32, columns: u32, rows: u32, gap: u32, padding: u32) -> u32 {
        self.set(index, |node| {
            node.grid_columns = columns;
            node.grid_rows = rows;
            node.gap = gap;
            node.padding = padding;
        })
    }

    pub fn text(&mut self, index: u32, content: &str) -> u32 {
        let start = self.text.len() as u32;
        self.text.extend_from_slice(content.as_bytes());
        self.set(index, |node| {
            node.text_start = start;
            node.text_length = content.len() as u32;
        })
    }

    pub fn text_words(&self) -> Vec<u32> {
        let mut bytes = self.text.clone();
        bytes.resize(bytes.len().div_ceil(4) * 4, 0);
        bytes.chunks(4).map(|word| u32::from_le_bytes([word[0], word[1], word[2], word[3]])).collect()
    }

    pub fn labelled(&mut self, parent: u32, kind: u32, place: [u32; 4], content: &str, edit: impl FnOnce(&mut Node)) -> u32 {
        let index = self.add(parent, kind, place);
        self.text(index, content);
        self.set(index, edit)
    }
}

pub struct DemoIds {
    pub product_buttons: Vec<u32>,
    pub disabled_product: u32,
    pub category_buttons: Vec<u32>,
    pub order_rows: Vec<u32>,
    pub slider: u32,
    pub toggle: u32,
    pub checkbox: u32,
    pub note_field: u32,
    pub pay_button: u32,
    pub products_panel: u32,
    pub sidebar: u32,
    pub order_panel: u32,
    pub totals: u32,
    pub totals_amount: u32,
}

const SPACE_4: u32 = 2;
const SPACE_8: u32 = 3;
const SPACE_12: u32 = 4;
const SPACE_16: u32 = 5;
const RADIUS_SMALL: u32 = 1;
const RADIUS_MEDIUM: u32 = 2;
const TEXT_TITLE: u32 = 1;

const PRODUCTS: [(&str, &str); 20] = [
    ("Espresso", "2.50"), ("Doppio", "3.10"), ("Americano", "2.90"), ("Flat white", "3.40"),
    ("Cappuccino", "3.20"), ("Latte", "3.30"), ("Mocha", "3.70"), ("Chai latte", "3.50"),
    ("Hot choc", "3.00"), ("Green tea", "2.40"), ("Croissant", "2.20"), ("Pain choc", "2.60"),
    ("Bagel", "3.80"), ("Toastie", "5.40"), ("Banana bread", "2.90"), ("Brownie", "2.70"),
    ("Orange juice", "3.20"), ("Water", "1.50"), ("Sparkling", "1.90"), ("Sold out", "0.00"),
];

const CATEGORIES: [&str; 8] = ["Coffee", "Tea", "Bakery", "Breakfast", "Lunch", "Cold drinks", "Snacks", "Specials"];

const ORDER_LINES: [&str; 6] =
    ["2x Espresso     5.00", "1x Flat white   3.40", "1x Croissant    2.20", "1x Toastie      5.40", "1x Brownie      2.70", "1x Water        1.50"];

fn build_header(scene: &mut Scene, root: u32) {
    let header = scene.add(root, KIND_SURFACE, slot(0, 0));
    scene.set(header, |n| n.fill_colour = COLOUR_HEADER);
    scene.grid(header, &[fr(1), fixed(70), fixed(24)], &[fr(1)], SPACE_12, SPACE_8);
    scene.labelled(header, KIND_LABEL, slot(0, 0), "Simple POS - Table 12", |n| {
        n.text_colour = COLOUR_ON_PRIMARY;
        n.text_size = TEXT_TITLE;
    });
    scene.labelled(header, KIND_TEXT_FIELD, slot(1, 0), "Search products", |n| {
        n.fill_colour = COLOUR_SURFACE;
        n.border_colour = COLOUR_BORDER;
        n.text_colour = COLOUR_TEXT_MUTED;
        n.radius = RADIUS_SMALL;
    });
    scene.labelled(header, KIND_BADGE, slot(2, 0), "OPEN", |n| {
        n.fill_colour = COLOUR_SUCCESS;
        n.text_colour = COLOUR_ON_PRIMARY;
        n.radius = RADIUS_PILL;
    });
}

fn build_sidebar(scene: &mut Scene, body: u32, ids: &mut DemoIds) {
    let sidebar = scene.add(body, KIND_SURFACE, slot(0, 0));
    scene.set(sidebar, |n| {
        n.fill_colour = COLOUR_SURFACE;
        n.border_colour = COLOUR_BORDER;
        n.radius = RADIUS_MEDIUM;
    });
    let rows: Vec<u32> = std::iter::repeat_n(fixed(12), 9).chain([fr(1)]).collect();
    scene.grid(sidebar, &[fr(1)], &rows, SPACE_4, SPACE_8);
    scene.labelled(sidebar, KIND_LABEL, slot(0, 0), "Categories", |n| n.text_colour = COLOUR_TEXT_MUTED);
    for (row, name) in CATEGORIES.iter().enumerate() {
        let selected = row == 0;
        let button = scene.labelled(sidebar, KIND_BUTTON, slot(0, row as u32 + 1), name, |n| {
            n.fill_colour = if selected { COLOUR_PRIMARY } else { COLOUR_SECONDARY };
            n.text_colour = if selected { COLOUR_ON_PRIMARY } else { COLOUR_TEXT };
            n.radius = RADIUS_SMALL;
        });
        ids.category_buttons.push(button);
    }
    ids.sidebar = sidebar;
}

fn build_products(scene: &mut Scene, body: u32, ids: &mut DemoIds) {
    let grid = scene.add(body, KIND_SURFACE, slot(1, 0));
    scene.even_grid(grid, 4, 5, SPACE_12, 0);
    for (index, (name, price)) in PRODUCTS.iter().enumerate() {
        let place = slot(index as u32 % 4, index as u32 / 4);
        let card = scene.add(grid, KIND_SURFACE, place);
        scene.set(card, |n| {
            n.fill_colour = COLOUR_SURFACE;
            n.border_colour = COLOUR_BORDER;
            n.radius = RADIUS_MEDIUM;
        });
        scene.grid(card, &[fr(1)], &[fr(1), fixed(7)], SPACE_4, SPACE_4);
        let state = match index {
            1 => STATE_HOVER,
            2 => STATE_PRESSED,
            5 => STATE_FOCUSED,
            19 => STATE_DISABLED,
            _ => 0,
        };
        let button = scene.labelled(card, KIND_BUTTON, slot(0, 0), name, |n| {
            n.fill_colour = COLOUR_SURFACE;
            n.text_colour = COLOUR_TEXT;
            n.radius = RADIUS_SMALL;
            n.state = state;
        });
        scene.labelled(card, KIND_BADGE, slot(0, 1), price, |n| {
            n.fill_colour = COLOUR_SECONDARY;
            n.text_colour = COLOUR_TEXT;
            n.radius = RADIUS_PILL;
        });
        if state == STATE_DISABLED {
            ids.disabled_product = button;
        } else {
            ids.product_buttons.push(button);
        }
    }
    ids.products_panel = grid;
}

fn build_order_controls(scene: &mut Scene, panel: u32, ids: &mut DemoIds) {
    let totals = scene.add(panel, KIND_SURFACE, slot(0, 8));
    scene.grid(totals, &[fr(1), fixed(30)], &[fr(1)], SPACE_8, 0);
    scene.labelled(totals, KIND_LABEL, slot(0, 0), "Total", |n| n.text_size = TEXT_TITLE);
    ids.totals_amount = scene.labelled(totals, KIND_LABEL, slot(1, 0), "20.20", |n| n.text_size = TEXT_TITLE);
    ids.totals = totals;
    let tip = scene.add(panel, KIND_SURFACE, slot(0, 9));
    scene.grid(tip, &[fixed(30), fr(1)], &[fr(1)], SPACE_8, 0);
    scene.labelled(tip, KIND_LABEL, slot(0, 0), "Tip 10%", |n| n.text_colour = COLOUR_TEXT_MUTED);
    ids.slider = scene.add(tip, KIND_SLIDER, slot(1, 0));
    scene.set(ids.slider, |n| n.value = 100);
    let options = scene.add(panel, KIND_SURFACE, slot(0, 10));
    scene.even_grid(options, 2, 1, SPACE_8, 0);
    ids.toggle = scene.labelled(options, KIND_TOGGLE, slot(0, 0), "Takeaway", |n| n.state = STATE_CHECKED);
    ids.checkbox = scene.labelled(options, KIND_CHECKBOX, slot(1, 0), "Receipt", |n| n.radius = RADIUS_SMALL);
    ids.note_field = scene.labelled(panel, KIND_TEXT_FIELD, slot(0, 11), "Note: oat milk", |n| {
        n.fill_colour = COLOUR_SURFACE;
        n.border_colour = COLOUR_BORDER;
        n.radius = RADIUS_SMALL;
        n.state = STATE_FOCUSED;
        n.value = 14;
    });
    let progress = scene.add(panel, KIND_PROGRESS, slot(0, 12));
    scene.set(progress, |n| n.value = 650);
    ids.pay_button = scene.labelled(panel, KIND_BUTTON, slot(0, 13), "Pay 20.20", |n| {
        n.fill_colour = COLOUR_PRIMARY;
        n.text_colour = COLOUR_ON_PRIMARY;
        n.text_size = TEXT_TITLE;
        n.radius = RADIUS_MEDIUM;
    });
}

fn build_order(scene: &mut Scene, body: u32, ids: &mut DemoIds) {
    let panel = scene.add(body, KIND_SURFACE, slot(2, 0));
    scene.set(panel, |n| {
        n.fill_colour = COLOUR_SURFACE;
        n.border_colour = COLOUR_BORDER;
        n.radius = RADIUS_MEDIUM;
    });
    let mut rows = vec![fixed(12)];
    rows.extend(std::iter::repeat_n(fixed(12), 6));
    rows.extend([fixed(4), fixed(12), fixed(12), fixed(12), fixed(12), fixed(4), fr(1)]);
    scene.grid(panel, &[fr(1)], &rows, SPACE_4, SPACE_8);
    scene.labelled(panel, KIND_LABEL, slot(0, 0), "Order #1042", |n| n.text_size = TEXT_TITLE);
    for (row, line) in ORDER_LINES.iter().enumerate() {
        let selected = row == 1;
        let list_row = scene.labelled(panel, KIND_LIST_ROW, slot(0, row as u32 + 1), line, |n| {
            n.fill_colour = if selected { COLOUR_SECONDARY } else { COLOUR_SURFACE };
            n.state = if selected { STATE_SELECTED } else { 0 };
        });
        ids.order_rows.push(list_row);
    }
    scene.add(panel, KIND_DIVIDER, slot(0, 7));
    build_order_controls(scene, panel, ids);
    ids.order_panel = panel;
}

pub fn demo_scene(viewport_width: u32, viewport_height: u32) -> (Scene, DemoIds) {
    let mut scene = Scene::new(viewport_width, viewport_height);
    let mut ids = DemoIds {
        product_buttons: Vec::new(),
        disabled_product: 0,
        category_buttons: Vec::new(),
        order_rows: Vec::new(),
        slider: 0,
        toggle: 0,
        checkbox: 0,
        note_field: 0,
        pay_button: 0,
        products_panel: 0,
        sidebar: 0,
        order_panel: 0,
        totals: 0,
        totals_amount: 0,
    };
    let root = scene.add(0, KIND_SURFACE, slot(0, 0));
    scene.set(root, |n| n.fill_colour = COLOUR_PAGE);
    scene.grid(root, &[fr(1)], &[fixed(16), fr(1)], 0, 0);
    build_header(&mut scene, root);
    let body = scene.add(root, KIND_SURFACE, slot(0, 1));
    scene.grid(body, &[fixed(55), fr(1), fixed(95)], &[fr(1)], SPACE_16, SPACE_16);
    build_sidebar(&mut scene, body, &mut ids);
    build_products(&mut scene, body, &mut ids);
    build_order(&mut scene, body, &mut ids);
    (scene, ids)
}

pub struct Defects {
    pub self_parent: u32,
    pub cycle_first: u32,
    pub cycle_second: u32,
    pub cycle_child: u32,
    pub deep_chain: Vec<u32>,
    pub long_name: u32,
    pub faint_price: u32,
    pub small_category: u32,
    pub off_scale_text: u32,
    pub overlap_pair: (u32, u32),
    pub too_wide_row: u32,
    pub stacked_badges: Vec<u32>,
    pub bad_slot: u32,
}

pub fn defect_scene() -> (Scene, DemoIds, Defects) {
    let (mut scene, ids) = demo_scene(1280, 800);
    let long_name = ids.product_buttons[0];
    scene.text(long_name, "Cappuccino grande");
    let faint_price = long_name + 1;
    scene.set(faint_price, |n| {
        n.fill_colour = COLOUR_SURFACE;
        n.text_colour = COLOUR_FAINT;
    });
    let small_category = ids.category_buttons[3];
    let sidebar_rows = scene.nodes[ids.sidebar as usize].row_tracks;
    scene.track_lists[sidebar_rows as usize][4] = fixed(8);
    let off_scale_text = ids.product_buttons[6];
    scene.set(off_scale_text, |n| n.text_size = 7);
    let totals_tracks = scene.nodes[ids.totals as usize].column_tracks;
    scene.track_lists[totals_tracks as usize][1] = fixed(100);
    let too_wide_row = ids.totals_amount;
    let overlap_first = scene.labelled(ids.products_panel, KIND_LABEL, span(1, 4, 2, 1), "Promo", |_| {});
    let overlap_pair = (ids.product_buttons[17] - 1, overlap_first);
    let stack_host = ids.product_buttons[10] - 1;
    let mut stacked_badges = Vec::new();
    for _ in 0..60 {
        let badge = scene.add(stack_host, KIND_BADGE, slot(0, 0));
        scene.set(badge, |n| {
            n.fill_colour = COLOUR_DANGER;
            n.radius = RADIUS_PILL;
        });
        stacked_badges.push(badge);
    }
    let self_parent = scene.add(ids.order_panel, KIND_BADGE, slot(0, 0));
    scene.set(self_parent, |n| n.parent = self_parent);
    let cycle_first = scene.add(0, KIND_SURFACE, slot(0, 0));
    let cycle_second = scene.add(cycle_first, KIND_SURFACE, slot(0, 0));
    scene.set(cycle_first, |n| n.parent = cycle_second);
    let cycle_child = scene.add(cycle_second, KIND_LABEL, slot(0, 0));
    let mut deep_chain = Vec::new();
    let mut parent = ids.products_panel + 1 + 4 * 3;
    for level in 0..20u32 {
        let node = scene.add(parent, KIND_SURFACE, slot(0, 0));
        scene.set(node, |n| {
            n.padding = 1;
            n.border_colour = if level % 2 == 0 { COLOUR_PRIMARY } else { COLOUR_SUCCESS };
        });
        deep_chain.push(node);
        parent = node;
    }
    let bad_slot = scene.add(ids.sidebar, KIND_BUTTON, slot(3, 0));
    let defects = Defects {
        self_parent,
        cycle_first,
        cycle_second,
        cycle_child,
        deep_chain,
        long_name,
        faint_price,
        small_category,
        off_scale_text,
        overlap_pair,
        too_wide_row,
        stacked_badges,
        bad_slot,
    };
    (scene, ids, defects)
}

pub struct Rng(u64);

impl Rng {
    pub fn new(seed: u64) -> Rng {
        Rng(seed.wrapping_mul(0x9e37_79b9_7f4a_7c15) ^ 0xd1b5_4a32_d192_ed03)
    }

    pub fn next(&mut self) -> u64 {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        self.0
    }

    pub fn below(&mut self, bound: u32) -> u32 {
        (self.next() % bound.max(1) as u64) as u32
    }

    pub fn range(&mut self, low: u32, high: u32) -> u32 {
        low + self.below(high - low + 1)
    }

    pub fn chance(&mut self, percent: u32) -> bool {
        self.below(100) < percent
    }

    pub fn chance_per_mille(&mut self, per_mille: u32) -> bool {
        self.below(1000) < per_mille
    }
}

fn random_track_list(rng: &mut Rng) -> TrackList {
    let mut list = [0u32; MAX_GRID_TRACKS as usize];
    for entry in list.iter_mut() {
        *entry = if rng.chance(60) { fr(rng.range(1, 4)) } else { fixed(rng.range(0, 40)) };
    }
    if rng.chance(10) {
        let broken = rng.below(6) as usize;
        list[broken] = if rng.chance(50) { fr(0) } else { fixed(MAX_FIXED_TRACK_UNITS + 1) };
    }
    list
}

fn random_token(rng: &mut Rng, count: u32, bad_per_mille: u32) -> u32 {
    if rng.chance_per_mille(bad_per_mille) { count + rng.below(5) } else { rng.below(count) }
}

fn random_colour(rng: &mut Rng) -> u32 {
    if rng.chance(25) {
        return COLOUR_NONE;
    }
    random_token(rng, PALETTE_SIZE, 20)
}

fn random_slot(rng: &mut Rng, parent: &Node, node: &mut Node) {
    let columns = parent.grid_columns.clamp(1, MAX_GRID_TRACKS);
    let rows = parent.grid_rows.clamp(1, MAX_GRID_TRACKS);
    node.column = rng.below(columns);
    node.row = rng.below(rows);
    node.column_span = rng.range(1, columns - node.column);
    node.row_span = rng.range(1, rows - node.row);
    if rng.chance_per_mille(5) {
        node.column_span = columns + 1;
    }
    if rng.chance_per_mille(5) {
        node.row = rows;
    }
}

fn random_parent(rng: &mut Rng, index: u32, dense: bool) -> u32 {
    if dense {
        return 0;
    }
    if rng.chance_per_mille(5) {
        return index + rng.below(3);
    }
    if rng.chance(20) {
        return index - 1;
    }
    rng.below(index)
}

fn random_node(rng: &mut Rng, scene: &Scene, index: u32, dense: bool) -> Node {
    let parent = if index == 0 { 0 } else { random_parent(rng, index, dense) };
    let kind = random_token(rng, KIND_COUNT, 3);
    let mut node = default_node(parent, kind, slot(0, 0));
    if index > 0 {
        let parent_node = scene.nodes.get(parent as usize).copied().unwrap_or_default();
        random_slot(rng, &parent_node, &mut node);
    }
    node.grid_columns = if rng.chance_per_mille(3) { 0 } else { rng.range(1, 6) };
    node.grid_rows = if rng.chance_per_mille(3) { MAX_GRID_TRACKS + 1 } else { rng.range(1, 6) };
    if index == 0 && dense {
        node.grid_columns = 1;
        node.grid_rows = 1;
    }
    node.gap = random_token(rng, SPACING_COUNT, 3);
    node.padding = random_token(rng, SPACING_COUNT, 3);
    let list_count = scene.track_lists.len() as u32;
    node.column_tracks = if rng.chance(50) { NO_TRACK_LIST } else { rng.below(list_count + 1) };
    node.row_tracks = if rng.chance(50) { NO_TRACK_LIST } else { rng.below(list_count + 1) };
    node.state = rng.below(64);
    node.value = if rng.chance(90) { rng.range(0, VALUE_MAX) } else { rng.range(0, 5000) };
    node.fill_colour = random_colour(rng);
    node.border_colour = random_colour(rng);
    node.text_colour = random_colour(rng);
    node.text_size = random_token(rng, TEXT_SIZE_COUNT, 20);
    node.radius = random_token(rng, RADIUS_COUNT, 20);
    let text_bytes = scene.text.len() as u32;
    if rng.chance(60) {
        node.text_start = rng.below(text_bytes);
        node.text_length = rng.below((text_bytes - node.text_start).min(40) + 1);
    }
    if rng.chance_per_mille(5) {
        node.text_length = text_bytes + 1;
    }
    if kind == KIND_TEXT_FIELD && rng.chance(80) {
        node.value = rng.below(node.text_length + 1);
    }
    node
}

pub fn random_inputs(rng: &mut Rng, rects: &[Rect], width: u32, height: u32, count: u32) -> Vec<InputEvent> {
    let kinds = [INPUT_POINTER_DOWN, INPUT_POINTER_MOVE, INPUT_POINTER_UP, INPUT_KEY, INPUT_NONE];
    (0..count)
        .map(|_| {
            let kind = kinds[rng.below(kinds.len() as u32) as usize];
            let (x, y) = if !rects.is_empty() && rng.chance(70) {
                let rect = rects[rng.below(rects.len() as u32) as usize];
                let inside_x = rect[0] + rng.below((rect[2] - rect[0]).max(1) as u32) as i32;
                let inside_y = rect[1] + rng.below((rect[3] - rect[1]).max(1) as u32) as i32;
                (inside_x, inside_y)
            } else {
                (rng.below(width + 40) as i32 - 20, rng.below(height + 40) as i32 - 20)
            };
            InputEvent { kind, x, y, key: rng.range(32, 126) }
        })
        .collect()
}

pub fn random_scene(seed: u64) -> Scene {
    let mut rng = Rng::new(seed);
    let width = rng.range(64, 1024);
    let height = rng.range(64, 768);
    let mut scene = Scene::new(width, height);
    let mut text = Vec::new();
    for _ in 0..rng.range(1, 600) {
        let byte = if rng.chance(97) { rng.range(32, 126) } else { rng.range(0, 255) };
        text.push(byte as u8);
    }
    scene.text = text;
    for _ in 0..rng.range(0, 12) {
        scene.track_lists.push(random_track_list(&mut rng));
    }
    let node_count = if rng.chance(10) { rng.range(1, 8) } else { rng.range(8, 300) };
    let dense = rng.chance(10);
    for index in 0..node_count {
        let node = random_node(&mut rng, &scene, index, dense);
        scene.nodes.push(node);
    }
    scene
}

pub fn random_hit_state(rng: &mut Rng, node_count: u32) -> HitState {
    let pick = |rng: &mut Rng| if rng.chance(60) { NO_NODE } else { rng.below(node_count + 4) };
    HitState { captured: pick(rng), hovered: pick(rng), focused: pick(rng), processed: rng.below(1000) }
}
