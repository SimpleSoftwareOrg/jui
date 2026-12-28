package dev.jui.platform;

import android.content.Context;
import android.graphics.Rect;
import android.os.Build;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.Log;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewParent;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityNodeProvider;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Collections;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;

@SuppressWarnings("deprecation")
final class JuiAccess extends AccessibilityNodeProvider {
    private static final int WORD = 4;
    private static final int NODE_WORDS = 12;
    private static final int DISABLED = 1;
    private static final int CHECKED = 2;
    private static final int EXPANDED = 8;
    private static final int HAS_EXPANDED = 16;
    private static final int SELECTED = 32;
    private static final int HAS_SELECTED = 64;
    private static final int FOCUSED = 128;
    private static final int FOCUSABLE = 256;
    private static final int BUSY = 4096;
    private static final int HIDDEN = 8192;
    private static final int REMOVED = 16384;
    private static final int HAS_CHECKED = 32768;
    private static final int LIVE_POLITE = 65536;
    private static final int LIVE_ASSERTIVE = 131072;
    private static final int READ_ONLY = 512;
    private static final int MULTI_LINE = 524288;
    private static final int ACTIVE = 1048576;
    private static final int POSITIONED = 2097152;
    private static final int PROTECTED = 4194304;
    private static final int READS_ON = 33554432;
    private static final int READS_BACK = 67108864;
    private static final int POSITION_WORDS = 5;
    private static final int ROLE_GRID = 27;
    private static final int ROLE_COLUMN_HEADER = 30;
    private static final int ROLE_LISTBOX = 32;
    private static final int ROLE_TREE = 34;
    private static final int ROLE_TEXT = 1;
    private static final int ROLE_GROUP = 3;
    private static final int ROLE_IMAGE = 4;
    private static final int ROLE_TEXTBOX = 6;
    private static final int ROLE_LIST = 7;
    private static final int NOBODY = 0;
    private static final long SCROLL_MS = 2000;
    private static final int FOCUS = 1;
    private static final int ACTIVATE = 2;
    private static final int DISMISS = 6;
    private static final int SCROLL_FORWARD = 7;
    private static final int SCROLL_BACKWARD = 8;
    private static final String TAG = "jui";
    private static final String[] CLASSES = {
        "android.view.View", "android.widget.TextView", "android.widget.Button", "android.view.ViewGroup", "android.widget.ImageView",
        "android.widget.CheckBox", "android.widget.EditText", "android.widget.ListView", "android.view.View", "android.view.View",
    };
    private static final String[] GRID_CLASSES = {
        "android.widget.GridView", "android.view.View", "android.view.View", "android.view.View", "android.widget.Spinner",
        "android.widget.ListView", "android.view.View", "android.widget.ListView", "android.view.View",
    };

    static final class Node {
        int id;
        int parent;
        int order;
        int role;
        int flags;
        final Rect box = new Rect();
        String name = "";
        String value = "";
        String description = "";
        final int[] position = new int[POSITION_WORDS];
        int rows;
        int columns;
        final List<Node> children = new ArrayList<Node>();

        boolean has(int flag) {
            return (flags & flag) != 0;
        }
    }

    static final class ByOrder implements Comparator<Node> {
        @Override
        public int compare(Node first, Node second) {
            return Integer.compare(first.order, second.order);
        }
    }

    private static final ByOrder BY_ORDER = new ByOrder();

    private final View host;
    private final AccessibilityManager manager;
    private final HashMap<Integer, Node> nodes = new HashMap<Integer, Node>();
    private final List<Node> roots = new ArrayList<Node>();
    private final List<Integer> spoken = new ArrayList<Integer>();
    private final int[] origin = new int[2];
    private final int[] corner = new int[2];
    private int focused = NOBODY;
    private int active = NOBODY;
    private int hovered = NOBODY;
    private int scrolled = NOBODY;
    private long scrolledAt;
    private boolean moved;
    private int insetLeft;
    private int insetTop;

    JuiAccess(View host) {
        this.host = host;
        manager = (AccessibilityManager) host.getContext().getSystemService(Context.ACCESSIBILITY_SERVICE);
    }

    void apply(byte[] update, boolean more) {
        ByteBuffer words = ByteBuffer.wrap(update).order(ByteOrder.LITTLE_ENDIAN);
        int count = update.length >= WORD ? words.getInt(0) : 0;
        int at = WORD;
        if (!moved && SystemClock.uptimeMillis() - scrolledAt > SCROLL_MS) {
            scrolled = NOBODY;
        }
        for (int index = 0; index < count && at + NODE_WORDS * WORD <= update.length; index++) {
            at = read(words, update, at);
        }
        link();
        announce(HOST_VIEW_ID, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
        activate(moved);
        if (moved && !more) {
            announce(scrolled, AccessibilityEvent.TYPE_VIEW_SCROLLED);
            scrolled = NOBODY;
            moved = false;
        }
        for (int id : spoken) {
            announce(id, AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED);
        }
        spoken.clear();
    }

    private int read(ByteBuffer words, byte[] update, int at) {
        int id = words.getInt(at);
        int flags = words.getInt(at + 4 * WORD);
        int text = at + (NODE_WORDS + ((flags & POSITIONED) != 0 ? POSITION_WORDS : 0)) * WORD;
        int nameLength = Math.max(0, Math.min(words.getInt(at + 9 * WORD), update.length - text));
        int valueLength = Math.max(0, Math.min(words.getInt(at + 10 * WORD), update.length - text - nameLength));
        int describedLength = Math.max(0, Math.min(words.getInt(at + 11 * WORD), update.length - text - nameLength - valueLength));
        if ((flags & REMOVED) != 0) {
            nodes.remove(id);
        } else {
            Node node = nodes.get(id);
            boolean known = node != null;
            if (!known) {
                node = new Node();
                nodes.put(id, node);
            }
            fill(node, words, at);
            moved = moved || node.parent == scrolled && scrolled != NOBODY;
            String name = new String(update, text, nameLength, StandardCharsets.UTF_8);
            String value = new String(update, text + nameLength, valueLength, StandardCharsets.UTF_8);
            String description = new String(update, text + nameLength + valueLength, describedLength, StandardCharsets.UTF_8);
            speak(node, known && !(name.equals(node.name) && value.equals(node.value) && description.equals(node.description)));
            node.name = name;
            node.value = value;
            node.description = description;
        }
        return text + ((nameLength + valueLength + describedLength + WORD - 1) & -WORD);
    }

    private void speak(Node node, boolean changed) {
        if (changed && node.has(LIVE_POLITE | LIVE_ASSERTIVE) && !node.has(HIDDEN)) {
            spoken.add(node.id);
        }
    }

    void inset(int left, int top) {
        for (Node node : nodes.values()) {
            node.box.offset(left - insetLeft, top - insetTop);
        }
        insetLeft = left;
        insetTop = top;
    }

    private void fill(Node node, ByteBuffer words, int at) {
        node.id = words.getInt(at);
        node.parent = words.getInt(at + WORD);
        node.order = words.getInt(at + 2 * WORD);
        node.role = words.getInt(at + 3 * WORD);
        node.flags = words.getInt(at + 4 * WORD);
        int left = insetLeft + words.getInt(at + 5 * WORD);
        int top = insetTop + words.getInt(at + 6 * WORD);
        node.box.set(left, top, left + words.getInt(at + 7 * WORD), top + words.getInt(at + 8 * WORD));
        for (int word = 0; word < POSITION_WORDS; word++) {
            node.position[word] = node.has(POSITIONED) ? words.getInt(at + (NODE_WORDS + word) * WORD) : 0;
        }
    }

    private static String classOf(Node node) {
        if (node != null && node.role >= ROLE_GRID && node.role < ROLE_GRID + GRID_CLASSES.length) {
            return GRID_CLASSES[node.role - ROLE_GRID];
        }
        return CLASSES[node != null && node.role >= 0 && node.role < CLASSES.length ? node.role : 0];
    }

    private static boolean collects(Node node) {
        return node.role == ROLE_GRID || node.role == ROLE_LIST || node.role == ROLE_LISTBOX || node.role == ROLE_TREE;
    }

    private void count(Node node) {
        Node parent = nodes.get(node.parent);
        for (int depth = 0; parent != null && !collects(parent) && depth < nodes.size(); depth++) {
            parent = nodes.get(parent.parent);
        }
        if (parent != null && node.has(POSITIONED)) {
            parent.rows = Math.max(parent.rows, node.position[1]);
            parent.columns = Math.max(parent.columns, node.position[3]);
        }
    }

    private void activate(boolean quiet) {
        int now = NOBODY;
        for (Node node : nodes.values()) {
            now = node.has(ACTIVE) ? node.id : now;
        }
        if (now != active && now != NOBODY && !quiet) {
            announce(now, AccessibilityEvent.TYPE_VIEW_FOCUSED);
        }
        active = now;
    }

    private void link() {
        roots.clear();
        for (Node node : nodes.values()) {
            node.children.clear();
            node.rows = 0;
            node.columns = 0;
        }
        for (Node node : nodes.values()) {
            count(node);
        }
        for (Node node : nodes.values()) {
            Node parent = nodes.get(node.parent);
            if (!node.has(HIDDEN)) {
                (parent == null ? roots : parent.children).add(node);
            }
        }
        Collections.sort(roots, BY_ORDER);
        for (Node node : nodes.values()) {
            Collections.sort(node.children, BY_ORDER);
        }
        if (!nodes.containsKey(focused)) {
            focused = NOBODY;
        }
    }

    @Override
    public AccessibilityNodeInfo createAccessibilityNodeInfo(int id) {
        if (id == HOST_VIEW_ID) {
            AccessibilityNodeInfo info = AccessibilityNodeInfo.obtain(host);
            host.onInitializeAccessibilityNodeInfo(info);
            for (Node root : roots) {
                info.addChild(host, root.id);
            }
            return info;
        }
        Node node = nodes.get(id);
        return node == null ? null : describe(node);
    }

    private AccessibilityNodeInfo describe(Node node) {
        AccessibilityNodeInfo info = AccessibilityNodeInfo.obtain(host, node.id);
        info.setPackageName(host.getContext().getPackageName());
        info.setClassName(classOf(node));
        Node parent = nodes.get(node.parent);
        if (parent == null) {
            info.setParent(host);
        } else {
            info.setParent(host, parent.id);
        }
        for (Node child : node.children) {
            info.addChild(host, child.id);
        }
        place(info, node);
        label(info, node);
        state(info, node);
        collect(info, node);
        return info;
    }

    private static void collect(AccessibilityNodeInfo info, Node node) {
        if (node.rows > 0 || node.columns > 0) {
            info.setCollectionInfo(AccessibilityNodeInfo.CollectionInfo.obtain(node.rows, Math.max(1, node.columns), false));
        }
        if (node.has(POSITIONED)) {
            int row = Math.max(0, node.position[0] - 1);
            int column = Math.max(0, node.position[2] - 1);
            boolean heading = node.role == ROLE_COLUMN_HEADER;
            info.setCollectionItemInfo(AccessibilityNodeInfo.CollectionItemInfo.obtain(row, 1, column, 1, heading, node.has(SELECTED)));
        }
        info.setScrollable(node.has(READS_ON | READS_BACK));
        if (node.has(READS_ON)) {
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_FORWARD);
        }
        if (node.has(READS_BACK)) {
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_SCROLL_BACKWARD);
        }
        if (node.has(HAS_EXPANDED) && !(node.has(EXPANDED) && node.role == ROLE_GRID && node.has(READ_ONLY))) {
            info.addAction(node.has(EXPANDED) ? AccessibilityNodeInfo.AccessibilityAction.ACTION_COLLAPSE
                                              : AccessibilityNodeInfo.AccessibilityAction.ACTION_EXPAND);
        }
    }

    private void place(AccessibilityNodeInfo info, Node node) {
        host.getRootView().getLocationOnScreen(origin);
        host.getLocationOnScreen(corner);
        Rect screen = new Rect(node.box);
        screen.union(screen.left + 1, screen.top + 1);
        screen.offset(origin[0], origin[1]);
        info.setBoundsInScreen(screen);
        Rect local = new Rect(screen);
        local.offset(-corner[0], -corner[1]);
        info.setBoundsInParent(local);
        View root = host.getRootView();
        Rect surface = new Rect(0, 0, root.getWidth(), root.getHeight());
        info.setVisibleToUser(!node.has(HIDDEN) && Rect.intersects(node.box, surface));
    }

    static String joined(String name, String value, String description) {
        String text = name;
        if (!value.isEmpty()) {
            text = text.isEmpty() ? value : text + ", " + value;
        }
        if (!description.isEmpty() && !description.equals(name) && !description.equals(value)) {
            text = text.isEmpty() ? description : text + ", " + description;
        }
        return text;
    }

    private static void label(AccessibilityNodeInfo info, Node node) {
        if (node.role == ROLE_TEXTBOX) {
            info.setEditable(!node.has(READ_ONLY));
            info.setText(node.value);
            info.setHintText(joined(node.name, "", node.description.equals(node.value) ? "" : node.description));
        } else if (node.role == ROLE_IMAGE) {
            info.setContentDescription(joined(node.name, "", node.description));
        } else if (!node.name.isEmpty() || !node.description.isEmpty() || node.role == ROLE_TEXT) {
            info.setText(joined(node.name, node.value, node.description));
        }
        if (node.has(LIVE_POLITE) || node.has(LIVE_ASSERTIVE)) {
            info.setLiveRegion(node.has(LIVE_ASSERTIVE) ? View.ACCESSIBILITY_LIVE_REGION_ASSERTIVE : View.ACCESSIBILITY_LIVE_REGION_POLITE);
        }
        if (node.has(BUSY) && Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            info.setStateDescription("Loading");
        }
    }

    private void state(AccessibilityNodeInfo info, Node node) {
        boolean actionable = node.has(FOCUSABLE) && !node.has(DISABLED);
        info.setImportantForAccessibility(actionable || node.role != ROLE_GROUP && node.role != ROLE_LIST);
        info.setEnabled(!node.has(DISABLED));
        info.setClickable(actionable);
        info.setFocusable(actionable);
        info.setFocused(node.has(FOCUSED) || node.has(ACTIVE));
        info.setScreenReaderFocusable(actionable || speaks(node) && !insideAction(node));
        info.setCheckable(node.has(HAS_CHECKED));
        info.setChecked(node.has(CHECKED));
        info.setSelected(node.has(HAS_SELECTED) && node.has(SELECTED));
        info.setMultiLine(node.has(MULTI_LINE));
        info.setPassword(node.has(PROTECTED));
        info.setAccessibilityFocused(node.id == focused);
        if (actionable) {
            info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_CLICK);
            if (!node.has(FOCUSED)) {
                info.addAction(AccessibilityNodeInfo.AccessibilityAction.ACTION_FOCUS);
            }
        }
        info.addAction(node.id == focused ? AccessibilityNodeInfo.AccessibilityAction.ACTION_CLEAR_ACCESSIBILITY_FOCUS
                                          : AccessibilityNodeInfo.AccessibilityAction.ACTION_ACCESSIBILITY_FOCUS);
    }

    private static boolean speaks(Node node) {
        return !node.name.isEmpty() || !node.value.isEmpty();
    }

    private boolean insideAction(Node node) {
        Node parent = nodes.get(node.parent);
        for (int depth = 0; parent != null && depth < nodes.size(); depth++) {
            if (parent.has(FOCUSABLE)) {
                return true;
            }
            parent = nodes.get(parent.parent);
        }
        return false;
    }

    @Override
    public boolean performAction(int id, int action, Bundle arguments) {
        if (id == HOST_VIEW_ID) {
            return host.performAccessibilityAction(action, arguments);
        }
        Node node = nodes.get(id);
        if (node == null) {
            return false;
        }
        switch (action) {
            case AccessibilityNodeInfo.ACTION_ACCESSIBILITY_FOCUS:
                return focus(node);
            case AccessibilityNodeInfo.ACTION_CLEAR_ACCESSIBILITY_FOCUS:
                return clear(node);
            case AccessibilityNodeInfo.ACTION_CLICK:
                return act(node, ACTIVATE);
            case AccessibilityNodeInfo.ACTION_EXPAND:
            case AccessibilityNodeInfo.ACTION_COLLAPSE:
                boolean open = action == AccessibilityNodeInfo.ACTION_COLLAPSE;
                if (!node.has(HAS_EXPANDED) || node.has(EXPANDED) != open) {
                    return false;
                }
                if (open && node.role == ROLE_GRID) {
                    return !node.has(READ_ONLY) && act(node, DISMISS);
                }
                return act(node, ACTIVATE);
            case AccessibilityNodeInfo.ACTION_FOCUS:
                return !node.has(FOCUSED) && act(node, FOCUS);
            case AccessibilityNodeInfo.ACTION_SCROLL_FORWARD:
                return node.has(READS_ON) && scroll(node, SCROLL_FORWARD);
            case AccessibilityNodeInfo.ACTION_SCROLL_BACKWARD:
                return node.has(READS_BACK) && scroll(node, SCROLL_BACKWARD);
            default:
                return false;
        }
    }

    private boolean scroll(Node node, int action) {
        Log.i(TAG, "accessibility action " + action + " on " + node.id + " role " + node.role);
        scrolled = node.id;
        scrolledAt = SystemClock.uptimeMillis();
        return JuiInput.act(node.id, action);
    }

    private boolean focus(Node node) {
        if (focused == node.id) {
            return false;
        }
        if (focused != NOBODY) {
            announce(focused, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
        }
        focused = node.id;
        Log.i(TAG, "accessibility focus " + node.id + " role " + node.role + " " + node.box.toShortString());
        host.invalidate();
        announce(node.id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUSED);
        return true;
    }

    private boolean clear(Node node) {
        if (focused != node.id) {
            return false;
        }
        focused = NOBODY;
        host.invalidate();
        announce(node.id, AccessibilityEvent.TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED);
        return true;
    }

    private boolean act(Node node, int action) {
        if (!node.has(FOCUSABLE) || node.has(DISABLED) || node.has(HIDDEN)) {
            return false;
        }
        Log.i(TAG, "accessibility action " + action + " on " + node.id + " role " + node.role);
        if (!JuiInput.act(node.id, action)) {
            return false;
        }
        if (action == ACTIVATE) {
            announce(node.id, AccessibilityEvent.TYPE_VIEW_CLICKED);
        }
        return true;
    }

    @Override
    public AccessibilityNodeInfo findFocus(int kind) {
        if (kind == AccessibilityNodeInfo.FOCUS_ACCESSIBILITY) {
            return focused == NOBODY ? null : createAccessibilityNodeInfo(focused);
        }
        for (Node node : nodes.values()) {
            if (node.has(FOCUSED)) {
                return describe(node);
            }
        }
        return null;
    }

    boolean hover(int action, float across, float down) {
        if (manager == null || !manager.isTouchExplorationEnabled()) {
            return false;
        }
        Node found = action == MotionEvent.ACTION_HOVER_EXIT ? null : under(across, down);
        int id = found == null ? NOBODY : found.id;
        if (id != hovered) {
            Log.i(TAG, "accessibility hover " + id + " at " + (int) across + "," + (int) down);
            if (hovered != NOBODY) {
                announce(hovered, AccessibilityEvent.TYPE_VIEW_HOVER_EXIT);
            }
            if (id != NOBODY) {
                announce(id, AccessibilityEvent.TYPE_VIEW_HOVER_ENTER);
            }
            hovered = id;
        }
        return true;
    }

    private Node under(float across, float down) {
        Node best = null;
        for (Node node : nodes.values()) {
            boolean inside = !node.has(HIDDEN) && node.box.contains((int) across, (int) down);
            if (inside && (node.has(FOCUSABLE) || speaks(node)) && (best == null || better(node, best))) {
                best = node;
            }
        }
        return best;
    }

    private static boolean better(Node node, Node best) {
        if (node.has(FOCUSABLE) != best.has(FOCUSABLE)) {
            return node.has(FOCUSABLE);
        }
        return node.box.width() * (long) node.box.height() < best.box.width() * (long) best.box.height();
    }

    private void announce(int id, int type) {
        ViewParent parent = host.getParent();
        if (manager == null || !manager.isEnabled() || parent == null) {
            return;
        }
        AccessibilityEvent event = AccessibilityEvent.obtain(type);
        event.setPackageName(host.getContext().getPackageName());
        event.setEnabled(true);
        Node node = nodes.get(id);
        if (id == HOST_VIEW_ID) {
            event.setSource(host);
            event.setContentChangeTypes(AccessibilityEvent.CONTENT_CHANGE_TYPE_SUBTREE);
        } else {
            event.setSource(host, id);
            if (type == AccessibilityEvent.TYPE_WINDOW_CONTENT_CHANGED) {
                event.setContentChangeTypes(AccessibilityEvent.CONTENT_CHANGE_TYPE_TEXT);
            }
            event.setClassName(classOf(node));
            if (node != null && !node.name.isEmpty()) {
                event.getText().add(node.name);
            }
        }
        parent.requestSendAccessibilityEvent(host, event);
    }
}
