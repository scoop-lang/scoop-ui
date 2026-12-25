package org.scooplang.window;

import android.graphics.Bitmap;
import android.graphics.Rect;
import android.graphics.drawable.BitmapDrawable;
import android.view.ActionMode;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import java.nio.ByteBuffer;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashMap;
import java.util.Map;

final class Overlays extends ActionMode.Callback2 {
  private final ScoopView view;
  private final Map<Integer, String> titles = new LinkedHashMap<>();
  private final Rect target = new Rect();
  private boolean systemTitles;
  private int flags;
  private ActionMode mode;
  private BitmapDrawable preview;
  private double previewWidth, previewHeight, hotX, hotY;

  Overlays(ScoopView view) { this.view = view; }

  void prepareMenu(double x, double y, double w, double h, boolean system) {
    dismissMenu();
    target.set((int)x, (int)y, (int)Math.ceil(x + w), (int)Math.ceil(y + h));
    systemTitles = system;
    titles.clear();
  }
  void addMenuItem(int role, byte[] label) {
    int name = 0;
    if (systemTitles) {
      switch (role) {
      case 4:
        name = android.R.string.cut;
        break;
      case 5:
        name = android.R.string.copy;
        break;
      case 6:
        name = android.R.string.paste;
        break;
      case 7:
        name = android.R.string.selectAll;
        break;
      default:
        break;
      }
    }
    titles.put(role, name == 0 ? new String(label, StandardCharsets.UTF_8)
                               : view.getResources().getString(name));
  }
  void presentMenu(int enabled) {
    flags = enabled;
    mode = view.startActionMode(this, ActionMode.TYPE_FLOATING);
    if (mode == null)
      throw new IllegalStateException("Text context menu unavailable");
  }
  void updateMenu(int enabled) {
    flags = enabled;
    if (mode != null)
      mode.invalidate();
  }
  void dismissMenu() {
    ActionMode active = mode;
    mode = null;
    if (active != null)
      active.finish();
  }
  @Override
  public boolean onCreateActionMode(ActionMode mode, Menu menu) {
    for (Map.Entry<Integer, String> entry : titles.entrySet())
      menu.add(Menu.NONE, entry.getKey(), Menu.NONE, entry.getValue())
          .setShowAsAction(MenuItem.SHOW_AS_ACTION_IF_ROOM);
    return true;
  }
  @Override
  public boolean onPrepareActionMode(ActionMode mode, Menu menu) {
    for (int role : titles.keySet())
      menu.findItem(role).setEnabled((flags & (1 << (role - 4))) != 0);
    return true;
  }
  @Override
  public boolean onActionItemClicked(ActionMode mode, MenuItem item) {
    boolean accepted =
        view.send(8, item.getItemId(), 0, 0, 0, 0, 0, 0, 0, null);
    dismissMenu();
    return accepted;
  }
  @Override
  public void onDestroyActionMode(ActionMode active) {
    if (mode == active) {
      mode = null;
      view.send(8, 0, 0, 0, 0, 0, 0, 0, 0, null);
    }
  }
  @Override
  public void onGetContentRect(ActionMode mode, View owner, Rect out) {
    out.set(target);
  }

  void startDragPreview(byte[] data, int width, int height, double w, double h,
                        double offsetX, double offsetY) {
    endDragPreview();
    Bitmap pixels = Bitmap.createBitmap(width, height, Bitmap.Config.ARGB_8888);
    pixels.copyPixelsFromBuffer(ByteBuffer.wrap(data));
    preview = new BitmapDrawable(view.getResources(), pixels);
    previewWidth = w;
    previewHeight = h;
    hotX = offsetX;
    hotY = offsetY;
    view.getOverlay().add(preview);
  }
  void dragPosition(double x, double y) {
    if (preview == null)
      return;
    int left = (int)Math.round(x - hotX);
    int top = (int)Math.round(y - hotY);
    preview.setBounds(left, top, left + (int)Math.ceil(previewWidth),
                      top + (int)Math.ceil(previewHeight));
  }
  void endDragPreview() {
    if (preview != null) {
      view.getOverlay().remove(preview);
      preview = null;
    }
  }
}
