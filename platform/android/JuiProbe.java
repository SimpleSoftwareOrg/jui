package dev.jui.platform;

import android.app.UiAutomation;
import android.view.accessibility.AccessibilityNodeInfo;

public final class JuiProbe {
    private static final int TRIES = 50;
    private static final int PAUSE_MS = 100;

    private JuiProbe() {
    }

    private static AccessibilityNodeInfo find(AccessibilityNodeInfo node, String text) {
        if (node == null || text.contentEquals(node.getText() == null ? "" : node.getText())) {
            return node;
        }
        for (int index = 0; index < node.getChildCount(); index++) {
            AccessibilityNodeInfo found = find(node.getChild(index), text);
            if (found != null) {
                return found;
            }
        }
        return null;
    }

    private static AccessibilityNodeInfo actionable(AccessibilityNodeInfo found) {
        AccessibilityNodeInfo node = found;
        while (node != null && !node.isFocusable()) {
            node = node.getParent();
        }
        return node;
    }

    private static AccessibilityNodeInfo await(UiAutomation automation, String text) throws InterruptedException {
        AccessibilityNodeInfo node = null;
        for (int tries = 0; node == null && tries < TRIES; tries++) {
            Thread.sleep(PAUSE_MS);
            node = actionable(find(automation.getRootInActiveWindow(), text));
        }
        return node;
    }

    public static void main(String[] arguments) throws ReflectiveOperationException, InterruptedException {
        Class<?> shell = Class.forName("com.android.uiautomator.core.UiAutomationShellWrapper");
        Object wrapper = shell.getConstructor().newInstance();
        shell.getMethod("connect").invoke(wrapper);
        UiAutomation automation = (UiAutomation) shell.getMethod("getUiAutomation").invoke(wrapper);
        for (int index = 0; index + 1 < arguments.length; index += 2) {
            AccessibilityNodeInfo node = await(automation, arguments[index]);
            boolean done = node != null && node.performAction(Integer.parseInt(arguments[index + 1]));
            System.out.println(arguments[index] + " " + arguments[index + 1] + " " + (node == null ? "missing" : done ? "done" : "refused"));
        }
        shell.getMethod("disconnect").invoke(wrapper);
        System.exit(0);
    }
}
