package org.scooplang.window;

import static android.view.accessibility.AccessibilityEvent.*;
import static android.view.accessibility.AccessibilityNodeInfo.*;
import static android.view.accessibility.AccessibilityNodeProvider.HOST_VIEW_ID;

import android.content.Context;
import android.graphics.Rect;
import android.os.Bundle;
import android.util.SparseArray;
import android.view.MotionEvent;
import android.view.SurfaceView;
import android.view.ViewParent;
import android.view.accessibility.AccessibilityEvent;
import android.view.accessibility.AccessibilityManager;
import android.view.accessibility.AccessibilityNodeInfo;
import android.view.accessibility.AccessibilityNodeInfo.AccessibilityAction;
import android.view.accessibility.AccessibilityNodeProvider;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.Comparator;
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

// API 30 needs obtain() and parent-relative bounds. The view owns virtual IDs,
// not native pointers, so the system may retain a node after it is removed.
@SuppressWarnings("deprecation")
abstract class ScoopAccessibility extends SurfaceView {
  private static final int NONE = Integer.MIN_VALUE;
  private static final int ENABLED = 1, READ_ONLY = 2, PASSWORD = 4, HIDDEN = 8,
                           IGNORED = 32;
  private static final int INVALID = 256, MULTILINE = 2048;
  private static final int SCROLL_RANGE = 4096;
  private static final int FOCUS = 8, SELECT_TEXT = 16, CONTEXT = 64,
                           BACKWARD = 256;
  private static final int FORWARD = 512, REVEAL = 1024, SET_NUMBER = 2048,
                           INCREMENT = 4096;
  private static final int DECREMENT = 8192, SELECT = 16384, EXPAND = 32768,
                           DISMISS = 65536;
  private static final String[] CLASSES = {
      "LinearLayout", "TextView",           "Button",     "CheckBox",
      "EditText",     "ScrollView",         "ScrollView", "Switch",
      "ToggleButton", "RadioButton",        "RadioGroup", "ImageView",
      "ListView",     "TextView",           "TextView",   "SeekBar",
      "ProgressBar",  "ListView",           "Button",     "TabWidget",
      "Button",       "FrameLayout",        "GridView",   "TextView",
      "TextView",     "TextView",           "Button",     "Space",
      "LinearLayout", "ExpandableListView", "TextView",   "Toolbar"};
  private static String text(byte[] bytes) {
    return bytes == null ? null : new String(bytes, StandardCharsets.UTF_8);
  }

  // Typed copy of one published row from android/accessibility.cpp.
  private static final class Node {
    final int id, role, flags, actions, checked, selected, expanded, live,
        anchor, cursor;
    final long key, owner, order, revision;
    final String label, description, automation, value, error;
    final Rect bounds = new Rect();
    final int rows, columns, selectionMode, row, column, rowSpan, columnSpan;
    final float minimum, maximum, current;
    final boolean horizontal;

    Node(int id, long[] n, double[] r, float scale, byte[] label,
         byte[] description, byte[] automation, byte[] value, byte[] error) {
      this.id = id;
      key = n[0];
      owner = n[1];
      order = n[2];
      revision = n[3];
      role = (int)n[4];
      flags = (int)n[5];
      actions = (int)n[6];
      checked = (int)n[7];
      selected = (int)n[8];
      expanded = (int)n[9];
      live = (int)n[10];
      anchor = (int)n[11];
      cursor = (int)n[12];
      this.label = text(label);
      this.description = text(description);
      this.automation = text(automation);
      this.value = text(value);
      this.error = text(error);
      rows = index(n[13] >= 0 ? n[13] : n[19]);
      columns = index(n[14] >= 0 ? n[14] : 1);
      row = index(n[15]);
      column = index(n[16]);
      rowSpan = index(n[17]);
      columnSpan = index(n[18]);
      selectionMode = (int)n[20] + 1;
      minimum = n[21] == 1 ? (float)r[4] : Float.NaN;
      maximum = (float)r[5];
      current = (float)r[6];
      if (n[22] != 0) {
        bounds.set((int)Math.floor(r[0] * scale), (int)Math.floor(r[1] * scale),
                   (int)Math.ceil((r[0] + r[2]) * scale),
                   (int)Math.ceil((r[1] + r[3]) * scale));
      }
      horizontal = n[23] == 1;
    }

    static int index(long n) {
      return n >= 0 && n <= Integer.MAX_VALUE ? (int)n : -1;
    }
    void describeDimensions(AccessibilityNodeInfo info) {
      // Android 11 and 12 pool these objects with their owning NodeInfo.
      if (rows >= 0 && columns >= 0)
        info.setCollectionInfo(
            CollectionInfo.obtain(rows, columns, role == 29, selectionMode));
      if (row >= 0 && column >= 0 && rowSpan > 0 && columnSpan > 0)
        info.setCollectionItemInfo(
            CollectionItemInfo.obtain(row, rowSpan, column, columnSpan,
                                      role == 24 || role == 25, selected == 1));
      if (Float.isFinite(minimum) && Float.isFinite(maximum) &&
          Float.isFinite(current))
        info.setRangeInfo(RangeInfo.obtain(RangeInfo.RANGE_TYPE_FLOAT, minimum,
                                           maximum, current));
    }
    boolean has(int mask) { return (actions & mask) != 0; }
    boolean writable() { return (flags & READ_ONLY) == 0; }
    int activation() {
      if (has(1))
        return 0;
      if (has(2) && writable())
        return 1;
      if (has(SELECT) && writable())
        return 15;
      if (has(EXPAND) && writable())
        return expanded == 1 ? 18 : 17;
      return role == 4 && has(FOCUS) ? 3 : -1;
    }
    boolean readable() {
      return !bounds.isEmpty() && role != 27 &&
          (actions != 0 || label != null || description != null ||
           value != null || (role != 0 && role != 5 && role != 6));
    }
    String className() {
      if (horizontal && (role == 5 || role == 6))
        return "android.widget.HorizontalScrollView";
      return "android.widget." + CLASSES[role];
    }
  }

  private final AccessibilityManager manager;
  private final Map<Long, Node> nodes = new HashMap<>();
  private final SparseArray<Node> exposed = new SparseArray<>();
  private final SparseArray<ArrayList<Integer>> children = new SparseArray<>();
  private final SparseArray<Integer> parents = new SparseArray<>();
  private final ArrayList<Node> staged = new ArrayList<>();
  private final ArrayList<Long> removed = new ArrayList<>();
  private boolean connected, replacing;
  private int nextId = 1, reading = NONE, input = NONE, hover = NONE;
  private final AccessibilityManager.AccessibilityStateChangeListener changes =
      enabled -> {
    if (enabled && connected)
      refreshAccessibility();
    else
      accessibilityReset();
  };

  ScoopAccessibility(Context context) {
    super(context);
    manager = context.getSystemService(AccessibilityManager.class);
    setImportantForAccessibility(IMPORTANT_FOR_ACCESSIBILITY_YES);
  }

  public abstract boolean send(int op, int a, int b, int c, int d, double x,
                               double y, double z, double w, Object payload);

  final void accessibilityBound() {
    connected = true;
    manager.addAccessibilityStateChangeListener(changes);
    if (manager.isEnabled())
      refreshAccessibility();
  }
  final void accessibilityUnbound() {
    manager.removeAccessibilityStateChangeListener(changes);
    connected = false;
    accessibilityReset();
  }
  private void refreshAccessibility() {
    send(11, -1, 0, 0, 0, 0, 0, 0, 0, null);
  }

  final void accessibilityReset() {
    nodes.clear();
    exposed.clear();
    children.clear();
    parents.clear();
    staged.clear();
    removed.clear();
    reading = input = hover = NONE;
  }
  final boolean accessibilityBegin(boolean reset) {
    if (!connected || !manager.isEnabled())
      return false;
    staged.clear();
    removed.clear();
    replacing = reset;
    return true;
  }
  final void accessibilityNode(long[] data, double[] bounds, byte[] label,
                               byte[] description, byte[] automation,
                               byte[] value, byte[] error) {
    Node old = nodes.get(data[0]);
    int id = old == null ? nextId++ : old.id;
    staged.add(new Node(id, data, bounds,
                        getResources().getDisplayMetrics().density, label,
                        description, automation, value, error));
  }
  final void accessibilityRemoved(long key) { removed.add(key); }

  private void attach(Map<Long, ArrayList<Node>> groups, long key, int parent) {
    ArrayList<Node> group = groups.get(key);
    if (group == null)
      return;
    group.sort(Comparator.comparingLong((Node n) -> n.order)
                   .thenComparingLong(n -> n.key));
    for (Node n : group) {
      if ((n.flags & HIDDEN) != 0)
        continue;
      if ((n.flags & IGNORED) != 0) {
        attach(groups, n.key, parent);
        continue;
      }
      exposed.put(n.id, n);
      parents.put(n.id, parent);
      if (children.get(parent) == null)
        children.put(parent, new ArrayList<>());
      children.get(parent).add(n.id);
      attach(groups, n.key, n.id);
    }
  }

  final void accessibilityCommit(long focused, boolean structure) {
    if (replacing)
      nodes.clear();
    for (long key : removed)
      nodes.remove(key);
    int selection = NONE;
    for (Node n : staged) {
      Node old = nodes.put(n.key, n);
      if (!structure && exposed.get(n.id) != null)
        exposed.put(n.id, n);
      if (old != null && n.anchor >= 0 &&
          (old.anchor != n.anchor || old.cursor != n.cursor))
        selection = n.id;
    }
    if (structure) {
      exposed.clear();
      parents.clear();
      children.clear();
      Map<Long, ArrayList<Node>> groups = new HashMap<>();
      for (Node n : nodes.values())
        groups.computeIfAbsent(n.owner, k -> new ArrayList<>()).add(n);
      attach(groups, 0L, HOST_VIEW_ID);
    }
    boolean changed = structure || !staged.isEmpty();
    staged.clear();
    removed.clear();
    int previous = input;
    Node n = nodes.get(focused);
    input = n != null && exposed.get(n.id) != null ? n.id : NONE;
    if (exposed.get(reading) == null || !exposed.get(reading).readable())
      setReading(NONE);
    if (exposed.get(hover) == null)
      hover = NONE;
    if (changed)
      notifyNode(HOST_VIEW_ID, TYPE_WINDOW_CONTENT_CHANGED, null);
    if (previous != input && input != NONE)
      notifyNode(input, TYPE_VIEW_FOCUSED, null);
    if (exposed.get(selection) != null)
      notifyNode(selection, TYPE_VIEW_TEXT_SELECTION_CHANGED, null);
  }

  private void notifyNode(int id, int type, String announcement) {
    ViewParent parent = getParent();
    if (parent == null || !connected || !manager.isEnabled())
      return;
    Node n = exposed.get(id);
    AccessibilityEvent event = AccessibilityEvent.obtain(type);
    event.setSource(this, id);
    event.setPackageName(getContext().getPackageName());
    event.setClassName(n == null ? "android.view.ViewGroup" : n.className());
    if (announcement != null)
      event.getText().add(announcement);
    if (type == TYPE_WINDOW_CONTENT_CHANGED)
      event.setContentChangeTypes(CONTENT_CHANGE_TYPE_SUBTREE);
    if (type == TYPE_VIEW_TEXT_SELECTION_CHANGED && n != null) {
      event.setFromIndex(Math.min(n.anchor, n.cursor));
      event.setToIndex(Math.max(n.anchor, n.cursor));
      event.setItemCount(n.value.length());
    }
    parent.requestSendAccessibilityEvent(this, event);
  }
  final void accessibilityAnnounce(long key, byte[] text, int priority) {
    Node n = nodes.get(key);
    if (key == 0 || (n != null && exposed.get(n.id) != null))
      notifyNode(n == null ? HOST_VIEW_ID : n.id, TYPE_ANNOUNCEMENT,
                 text(text));
  }
  private void setReading(int id) {
    if (reading == id)
      return;
    int old = reading;
    reading = id;
    if (old != NONE)
      notifyNode(old, TYPE_VIEW_ACCESSIBILITY_FOCUS_CLEARED, null);
    if (reading != NONE)
      notifyNode(reading, TYPE_VIEW_ACCESSIBILITY_FOCUSED, null);
  }

  @Override
  public boolean dispatchHoverEvent(MotionEvent event) {
    if (connected && manager.isTouchExplorationEnabled()) {
      int action = event.getActionMasked();
      if (action == MotionEvent.ACTION_HOVER_EXIT) {
        accessibilityHover(0);
        return true;
      }
      if (action == MotionEvent.ACTION_HOVER_ENTER ||
          action == MotionEvent.ACTION_HOVER_MOVE)
        return send(11, -2, 0, 0, 0, event.getX(), event.getY(), 0, 0, null);
    }
    return super.dispatchHoverEvent(event);
  }
  final void accessibilityHover(long key) {
    Node n = nodes.get(key);
    while (n != null && (exposed.get(n.id) == null || !n.readable()))
      n = nodes.get(n.owner);
    int id = n == null ? NONE : n.id;
    if (hover == id)
      return;
    if (id != NONE)
      notifyNode(id, TYPE_VIEW_HOVER_ENTER, null);
    if (hover != NONE)
      notifyNode(hover, TYPE_VIEW_HOVER_EXIT, null);
    hover = id;
  }

  private boolean enabled(Node n) {
    for (; n != null; n = nodes.get(n.owner))
      if ((n.flags & ENABLED) == 0)
        return false;
    return isEnabled();
  }

  private Node scroll(Node n, boolean forward) {
    int mask = forward ? FORWARD | INCREMENT : BACKWARD | DECREMENT;
    if (n.has(mask) && n.writable())
      return n;
    List<Integer> group = children.get(n.id);
    if (group != null && (n.role == 4 || n.role == 5)) {
      for (boolean horizontal : new boolean[] {false, true}) {
        for (int id : group) {
          Node bar = exposed.get(id);
          if (bar.role == 6 && bar.horizontal == horizontal && bar.has(mask) &&
              (bar.flags & SCROLL_RANGE) != 0 && bar.writable() && enabled(bar))
            return bar;
        }
      }
    }
    return null;
  }

  private AccessibilityNodeInfo describe(int id) {
    if (!connected)
      return null;
    AccessibilityNodeInfo info;
    if (id == HOST_VIEW_ID) {
      info = AccessibilityNodeInfo.obtain(this);
      onInitializeAccessibilityNodeInfo(info);
      info.setClassName("android.view.ViewGroup");
    } else {
      Node n = exposed.get(id);
      if (n == null)
        return null;
      info = AccessibilityNodeInfo.obtain(this, id);
      info.setPackageName(getContext().getPackageName());
      info.setClassName(n.className());
      int parent = parents.get(id);
      info.setParent(this, parent);
      Rect rect = new Rect(n.bounds);
      Node owner = exposed.get(parent);
      if (owner != null)
        rect.offset(-owner.bounds.left, -owner.bounds.top);
      info.setBoundsInParent(rect);
      int[] location = new int[2];
      getLocationOnScreen(location);
      rect.set(n.bounds);
      rect.offset(location[0], location[1]);
      info.setBoundsInScreen(rect);
      info.setVisibleToUser(isShown() && getWindowVisibility() == VISIBLE &&
                            getHolder().getSurface().isValid() &&
                            !rect.isEmpty());
      info.setScreenReaderFocusable(n.readable());
      info.setAccessibilityFocused(id == reading);
      if (n.readable())
        info.addAction(id == reading ? ACTION_CLEAR_ACCESSIBILITY_FOCUS
                                     : ACTION_ACCESSIBILITY_FOCUS);
      info.setHeading(n.role == 14 || n.role == 24 || n.role == 25);
      info.setPassword((n.flags & PASSWORD) != 0);
      info.setMultiLine((n.flags & MULTILINE) != 0);
      info.setContentInvalid((n.flags & INVALID) != 0);
      info.setCheckable(n.checked >= 0);
      info.setChecked(n.checked == 1);
      info.setSelected(n.selected == 1);
      info.setLiveRegion(n.live);
      n.describeDimensions(info);
      if (n.error != null)
        info.setError(n.error);
      if (n.automation != null)
        info.setViewIdResourceName(n.automation);
      if (n.value != null)
        info.setText(n.value);
      if (n.role == 4 && n.label != null)
        info.setHintText(n.label);
      String label =
          n.label != null && !n.label.equals(n.value) ? n.label : null;
      if (n.description != null)
        label = label == null ? n.description : label + ", " + n.description;
      if (label != null)
        info.setContentDescription(label);
      if (n.anchor >= 0 && n.cursor >= 0)
        info.setTextSelection(Math.min(n.anchor, n.cursor),
                              Math.max(n.anchor, n.cursor));
      boolean enabled = enabled(n);
      info.setEnabled(enabled);
      info.setFocused(id == input && hasWindowFocus());
      info.setFocusable(n.has(FOCUS));
      info.setClickable(n.activation() >= 0);
      info.setLongClickable(n.has(CONTEXT));
      info.setEditable(n.role == 4 && n.writable() && n.has(4));
      info.setDismissable(n.has(DISMISS));
      boolean forward = scroll(n, true) != null, backward =
                                                     scroll(n, false) != null;
      info.setScrollable(forward || backward);
      if (enabled) {
        if (info.isFocusable())
          info.addAction(id == input ? ACTION_CLEAR_FOCUS : ACTION_FOCUS);
        if (info.isClickable())
          info.addAction(ACTION_CLICK);
        if (info.isLongClickable())
          info.addAction(ACTION_LONG_CLICK);
        if (info.isEditable())
          info.addAction(ACTION_SET_TEXT);
        if (info.isDismissable())
          info.addAction(ACTION_DISMISS);
        if (n.has(SELECT_TEXT) && n.value != null)
          info.addAction(ACTION_SET_SELECTION);
        if (n.writable() && n.has(SELECT))
          info.addAction(n.selected == 1 ? ACTION_CLEAR_SELECTION
                                         : ACTION_SELECT);
        if (n.writable() && n.has(EXPAND))
          info.addAction(n.expanded == 1 ? ACTION_COLLAPSE : ACTION_EXPAND);
        if (n.has(REVEAL))
          info.addAction(AccessibilityAction.ACTION_SHOW_ON_SCREEN);
        if (n.writable() && n.has(SET_NUMBER))
          info.addAction(AccessibilityAction.ACTION_SET_PROGRESS);
        if (forward)
          info.addAction(ACTION_SCROLL_FORWARD);
        if (backward)
          info.addAction(ACTION_SCROLL_BACKWARD);
      }
    }
    List<Integer> group = children.get(id);
    if (group != null)
      for (int child : group)
        info.addChild(this, child);
    return info;
  }

  private boolean perform(Node n, int action, Bundle args) {
    if (action == ACTION_ACCESSIBILITY_FOCUS ||
        action == ACTION_CLEAR_ACCESSIBILITY_FOCUS) {
      if (!n.readable() ||
          (action == ACTION_ACCESSIBILITY_FOCUS) == (n.id == reading))
        return false;
      setReading(n.id == reading ? NONE : n.id);
      return true;
    }
    if (!enabled(n))
      return false;
    Object payload = null;
    int op;
    double position = 0;
    switch (action) {
    case ACTION_CLICK:
      op = n.activation();
      break;
    case ACTION_LONG_CLICK:
      op = 7;
      break;
    case ACTION_FOCUS:
      op = 3;
      break;
    case ACTION_CLEAR_FOCUS:
      op = 4;
      break;
    case ACTION_SET_TEXT:
      CharSequence text =
          args == null
              ? null
              : args.getCharSequence(ACTION_ARGUMENT_SET_TEXT_CHARSEQUENCE);
      if (text == null || !n.writable())
        return false;
      payload = text.toString().getBytes(StandardCharsets.UTF_8);
      op = 2;
      break;
    case ACTION_SET_SELECTION:
      if (args == null || n.value == null)
        return false;
      payload = new long[] {
          n.revision, args.getInt(ACTION_ARGUMENT_SELECTION_START_INT, -1),
          args.getInt(ACTION_ARGUMENT_SELECTION_END_INT, -1)};
      op = 5;
      break;
    case ACTION_SCROLL_FORWARD:
    case ACTION_SCROLL_BACKWARD:
      boolean forward = action == ACTION_SCROLL_FORWARD;
      n = scroll(n, forward);
      if (n == null)
        return false;
      op = forward ? (n.has(FORWARD) ? 10 : 13) : (n.has(BACKWARD) ? 9 : 14);
      break;
    case ACTION_SELECT:
      op = 15;
      break;
    case ACTION_CLEAR_SELECTION:
      op = 16;
      break;
    case ACTION_EXPAND:
      op = 17;
      break;
    case ACTION_COLLAPSE:
      op = 18;
      break;
    case ACTION_DISMISS:
      op = 19;
      break;
    default:
      if (action == AccessibilityAction.ACTION_SHOW_ON_SCREEN.getId())
        op = 11;
      else if (action == AccessibilityAction.ACTION_SET_PROGRESS.getId() &&
               args != null) {
        position = args.getFloat(ACTION_ARGUMENT_PROGRESS_VALUE, Float.NaN);
        if (!Double.isFinite(position))
          return false;
        op = 12;
      } else
        return false;
    }
    if (op < 0 || !send(11, op, (int)n.key, (int)(n.key >>> 32), 0, position, 0,
                        0, 0, payload))
      return false;
    if (action == ACTION_CLICK && exposed.get(n.id) != null)
      notifyNode(n.id, TYPE_VIEW_CLICKED, null);
    return true;
  }

  private final AccessibilityNodeProvider provider =
      new AccessibilityNodeProvider() {
        @Override
        public AccessibilityNodeInfo createAccessibilityNodeInfo(int id) {
          return describe(id);
        }

        @Override
        public AccessibilityNodeInfo findFocus(int type) {
          int id = type == FOCUS_ACCESSIBILITY               ? reading
                   : type == FOCUS_INPUT && hasWindowFocus() ? input
                                                             : NONE;
          return id == NONE ? null : describe(id);
        }

        @Override
        public boolean performAction(int id, int action, Bundle args) {
          if (!connected)
            return false;
          if (id == HOST_VIEW_ID)
            return performAccessibilityAction(action, args);
          Node n = exposed.get(id);
          return n != null && perform(n, action, args);
        }

        @Override
        public List<AccessibilityNodeInfo> findAccessibilityNodeInfosByText(
            String text, int id) {
          List<AccessibilityNodeInfo> found = new ArrayList<>();
          if (!connected || text == null)
            return found;
          String query = text.toLowerCase(Locale.ROOT);
          ArrayList<Integer> pending = new ArrayList<>();
          pending.add(id);
          for (int i = 0; i < pending.size(); ++i) {
            int candidate = pending.get(i);
            Node n = exposed.get(candidate);
            if (n != null &&
                (contains(n.label, query) || contains(n.description, query) ||
                 contains(n.value, query)))
              found.add(describe(candidate));
            List<Integer> group = children.get(candidate);
            if (group != null)
              pending.addAll(group);
          }
          return found;
        }

        private boolean contains(String value, String query) {
          return value != null &&
              value.toLowerCase(Locale.ROOT).contains(query);
        }
      };

  @Override
  public AccessibilityNodeProvider getAccessibilityNodeProvider() {
    return connected ? provider : null;
  }
}
