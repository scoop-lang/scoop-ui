package org.scooplang.window;

import android.graphics.Matrix;
import android.text.Editable;
import android.text.InputType;
import android.text.Selection;
import android.text.SpannableStringBuilder;
import android.view.KeyEvent;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.CursorAnchorInfo;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import java.nio.charset.StandardCharsets;
import java.text.BreakIterator;

/**
 * Projects pending IME edits locally until Scoop acknowledges their sequence.
 */
final class TextConnection extends BaseInputConnection {
  private final ScoopView view;
  private final InputMethodManager manager;
  private final int id;
  private final Editable text = new SpannableStringBuilder();
  private int purpose;
  private boolean live = true;
  private boolean publishing;

  TextConnection(ScoopView view, int id) {
    super(view, true);
    this.view = view;
    this.id = id;
    manager = view.getContext().getSystemService(InputMethodManager.class);
    Selection.setSelection(text, 0);
  }

  @Override
  public Editable getEditable() {
    return text;
  }

  void retire() { live = false; }

  boolean setPurpose(int value) {
    if (purpose == value)
      return false;
    purpose = value;
    return true;
  }

  void configure(EditorInfo info) {
    switch (purpose) {
    case 1:
      info.inputType = InputType.TYPE_CLASS_NUMBER;
      break;
    case 2:
      info.inputType =
          InputType.TYPE_CLASS_NUMBER | InputType.TYPE_NUMBER_FLAG_DECIMAL;
      break;
    case 3:
      info.inputType = InputType.TYPE_CLASS_TEXT |
                       InputType.TYPE_TEXT_VARIATION_EMAIL_ADDRESS;
      break;
    case 4:
      info.inputType =
          InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_URI;
      break;
    case 5:
      info.inputType = InputType.TYPE_CLASS_PHONE;
      break;
    case 6:
      info.inputType =
          InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD;
      break;
    default:
      info.inputType = InputType.TYPE_CLASS_TEXT;
    }
    info.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI |
                      (purpose == 7 ? EditorInfo.IME_ACTION_SEARCH
                                    : EditorInfo.IME_ACTION_DONE);
    info.initialSelStart = anchor();
    info.initialSelEnd = cursor();
    info.setInitialSurroundingText(text);
  }

  private int anchor() { return Selection.getSelectionStart(text); }
  private int cursor() { return Selection.getSelectionEnd(text); }
  private int start() { return Math.min(anchor(), cursor()); }
  private int end() { return Math.max(anchor(), cursor()); }
  private int markStart() { return getComposingSpanStart(text); }
  private int markEnd() { return getComposingSpanEnd(text); }

  private boolean boundary(int position) {
    return position >= 0 && position <= text.length() &&
        (position == 0 || position == text.length() ||
         !Character.isSurrogatePair(text.charAt(position - 1),
                                    text.charAt(position)));
  }

  private int bytes(int position) {
    return text.subSequence(0, position)
        .toString()
        .getBytes(StandardCharsets.UTF_8)
        .length;
  }
  private static int utf16(byte[] bytes, int offset) {
    return offset < 0
        ? -1
        : new String(bytes, 0, offset, StandardCharsets.UTF_8).length();
  }

  void publish(byte[] bytes, int anchor, int cursor, int start, int end) {
    if (!live)
      return;
    publishing = true;
    try {
      String value = new String(bytes, StandardCharsets.UTF_8);
      removeComposingSpans(text);
      if (!value.contentEquals(text))
        text.replace(0, text.length(), value);
      Selection.setSelection(text, utf16(bytes, anchor), utf16(bytes, cursor));
      if (start >= 0 && end > start)
        super.setComposingRegion(utf16(bytes, start), utf16(bytes, end));
    } finally {
      publishing = false;
    }
    notifySelection();
  }

  private void notifySelection() {
    manager.updateSelection(view, anchor(), cursor(), markStart(), markEnd());
  }

  void caret(float x, float y, float w, float h) {
    int[] xy = new int[2];
    view.getLocationOnScreen(xy);
    Matrix matrix = new Matrix();
    matrix.setTranslate(xy[0], xy[1]);
    CursorAnchorInfo info =
        new CursorAnchorInfo.Builder()
            .setMatrix(matrix)
            .setSelectionRange(anchor(), cursor())
            .setInsertionMarkerLocation(
                x, y, y + h, y + h, CursorAnchorInfo.FLAG_HAS_VISIBLE_REGION)
            .build();
    manager.updateCursorAnchorInfo(view, info);
  }

  private boolean replace(int left, int right, CharSequence value, int relative,
                          boolean composing) {
    if (!live || !boundary(left) || !boundary(right) || left > right)
      return false;
    int from = bytes(left);
    int to = bytes(right);
    String inserted = value.toString();
    removeComposingSpans(text);
    text.replace(left, right, inserted);
    int limit = left + inserted.length();
    long requested =
        relative > 0 ? (long)limit + relative - 1 : (long)left + relative;
    int position = (int)Math.max(0L, Math.min(text.length(), requested));
    if (!boundary(position))
      position++;
    if (composing && limit > left) {
      super.setComposingRegion(left, limit);
      position = Math.max(left, Math.min(position, limit));
    }
    Selection.setSelection(text, position);
    int selected = bytes(position) - (composing ? from : 0);
    boolean sent = view.send(6, composing ? 0 : 1, from, to, id, selected,
                             selected, 0, 0, inserted);
    notifySelection();
    return sent;
  }

  private boolean insert(CharSequence value, int relative, boolean composing) {
    int left = markStart() >= 0 ? markStart() : start();
    int right = markEnd() >= 0 ? markEnd() : end();
    return replace(left, right, value, relative,
                   composing && value.length() > 0);
  }

  @Override
  public boolean commitText(CharSequence value, int relative) {
    return insert(value, relative, false);
  }
  @Override
  public boolean setComposingText(CharSequence value, int relative) {
    return insert(value, relative, true);
  }
  @Override
  public boolean finishComposingText() {
    if (!live || publishing || markStart() < 0)
      return true;
    removeComposingSpans(text);
    notifySelection();
    return view.send(6, 2, 0, 0, id, 0, 0, 0, 0, null);
  }
  @Override
  public boolean setComposingRegion(int a, int b) {
    int left = Math.min(a, b), right = Math.max(a, b);
    if (!live || !boundary(left) || !boundary(right))
      return false;
    if (left == right)
      return finishComposingText();
    if (markStart() == left && markEnd() == right)
      return true;
    // IMEs may annotate an earlier word after the next key has arrived.
    // Marking existing text must never move the hardware insertion point.
    if (!super.setComposingRegion(left, right))
      return false;
    if (start() < left || end() > right)
      return true;
    int first = bytes(left);
    return view.send(6, 0, first, bytes(right), id, bytes(anchor()) - first,
                     bytes(cursor()) - first, 0, 0,
                     text.subSequence(left, right).toString());
  }

  @Override
  public boolean setSelection(int a, int b) {
    if (!live || !boundary(a) || !boundary(b))
      return false;
    if (a == anchor() && b == cursor())
      return true;
    if (markStart() >= 0 &&
        (Math.min(a, b) < markStart() || Math.max(a, b) > markEnd()))
      finishComposingText();
    Selection.setSelection(text, a, b);
    notifySelection();
    return view.send(6, 4, bytes(a), bytes(b), id, 0, 0, 0, 0, null);
  }

  @Override
  public boolean deleteSurroundingText(int before, int after) {
    if (!live || before < 0 || after < 0)
      return false;
    int first = Math.max(start() - before, 0);
    int last = end() + Math.min(after, text.length() - end());
    if (!boundary(first))
      first--;
    if (!boundary(last))
      last++;
    int anchor = anchor() - start(), cursor = cursor() - start();
    String keep = text.subSequence(start(), end()).toString();
    return replace(first, last, keep, 1, false) &&
        setSelection(first + anchor, first + cursor);
  }
  @Override
  public boolean deleteSurroundingTextInCodePoints(int before, int after) {
    if (before < 0 || after < 0)
      return false;
    int left = Character.offsetByCodePoints(
        text, start(),
        -Math.min(before, Character.codePointCount(text, 0, start())));
    int right = Character.offsetByCodePoints(
        text, end(),
        Math.min(after, Character.codePointCount(text, end(), text.length())));
    return deleteSurroundingText(start() - left, right - end());
  }
  @Override
  public boolean performEditorAction(int action) {
    return commitText("\n", 1);
  }
  @Override
  public boolean performContextMenuAction(int action) {
    int command;
    switch (action) {
    case android.R.id.cut:
      command = 4;
      break;
    case android.R.id.copy:
      command = 5;
      break;
    case android.R.id.paste:
      command = 6;
      break;
    case android.R.id.selectAll:
      command = 7;
      break;
    default:
      return false;
    }
    return view.send(8, command, 1, 0, 0, 0, 0, 0, 0, null);
  }

  @Override
  public boolean sendKeyEvent(KeyEvent key) {
    return hardware(key) || view.dispatchKeyEvent(key);
  }

  boolean hardware(KeyEvent key) {
    if (!live || key.isCtrlPressed() || key.isMetaPressed() ||
        key.isAltPressed())
      return false;
    int code = key.getKeyCode();
    boolean down = key.getAction() == KeyEvent.ACTION_DOWN;
    if (code == KeyEvent.KEYCODE_DEL || code == KeyEvent.KEYCODE_FORWARD_DEL) {
      if (!down)
        return true;
      int first = start(), last = end();
      if (first == last) {
        BreakIterator clusters = BreakIterator.getCharacterInstance();
        clusters.setText(text.toString());
        if (code == KeyEvent.KEYCODE_DEL)
          first = clusters.preceding(first);
        else
          last = clusters.following(last);
      }
      if (first < 0 || last < 0)
        return true;
      return replace(first, last, "", 1, false);
    }
    int scalar = key.getUnicodeChar();
    if (scalar < 32 || !Character.isValidCodePoint(scalar))
      return false;
    // A physical key edits the selection. Only the IME's commitText replaces
    // its entire composing span (which may just be a suggestion underline).
    return !down || replace(start(), end(),
                            new String(Character.toChars(scalar)), 1, false);
  }
}
