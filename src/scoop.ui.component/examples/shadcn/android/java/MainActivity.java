package org.scooplang.gallery;

import android.app.Activity;
import android.content.res.Configuration;
import android.graphics.Insets;
import android.os.Bundle;
import android.system.ErrnoException;
import android.system.Os;
import android.view.View;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.widget.FrameLayout;
import org.scooplang.window.ScoopView;

public final class MainActivity extends Activity {
  private ScoopView scene;

  @Override
  protected void onCreate(Bundle state) {
    super.onCreate(state);
    try {
      Os.setenv("TMPDIR", getCacheDir().getAbsolutePath(), true);
    } catch (ErrnoException error) {
      throw new IllegalStateException("Cannot set the app cache directory",
                                      error);
    }
    getWindow().setDecorFitsSystemWindows(false);
    FrameLayout root = new FrameLayout(this);
    scene = new ScoopView(this);
    root.addView(scene);
    root.setOnApplyWindowInsetsListener((view, insets) -> {
      Insets safe = insets.getInsets(WindowInsets.Type.systemBars() |
                                     WindowInsets.Type.displayCutout());
      view.setPadding(safe.left, safe.top, safe.right, safe.bottom);
      scene.keyboardInsets(insets, safe.bottom);
      return WindowInsets.CONSUMED;
    });
    setContentView(root);
    updateAppearance();
  }

  private void updateAppearance() {
    boolean dark =
        (getResources().getConfiguration().uiMode &
         Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES;
    View decor = getWindow().getDecorView();
    decor.setBackgroundColor(dark ? 0xff101114 : 0xfffafafa);
    int mask = WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS |
               WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS;
    WindowInsetsController controller = decor.getWindowInsetsController();
    if (controller != null)
      controller.setSystemBarsAppearance(dark ? 0 : mask, mask);
    scene.refresh();
  }

  @Override
  protected void onResume() {
    super.onResume();
    scene.foreground(true);
  }
  @Override
  protected void onPause() {
    scene.foreground(false);
    super.onPause();
  }
  @Override
  protected void onDestroy() {
    scene.close();
    super.onDestroy();
  }
  @Override
  public void onConfigurationChanged(Configuration config) {
    super.onConfigurationChanged(config);
    updateAppearance();
  }
  @Override
  public void onLowMemory() {
    super.onLowMemory();
    if (scene != null)
      scene.memoryWarning();
  }
}
