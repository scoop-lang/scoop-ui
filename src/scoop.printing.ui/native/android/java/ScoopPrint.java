package org.scooplang.printing;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.os.CancellationSignal;
import android.os.OperationCanceledException;
import android.os.ParcelFileDescriptor;
import android.print.PageRange;
import android.print.PrintAttributes;
import android.print.PrintDocumentAdapter;
import android.print.PrintDocumentInfo;
import android.print.PrintJob;
import android.print.PrintJobInfo;
import android.print.PrintManager;
import java.io.IOException;
import java.io.OutputStream;
import org.scooplang.window.ScoopView;

/**
 * One registration per ScoopView. Entry points and session results run on the
 * UI thread.
 */
public final class ScoopPrint {
  private static final int RESULT = 16;
  private static final int COMPLETE = 1, CANCELLED = 2, FAILED = 3,
                           HANDED_OFF = 4, UNKNOWN = 5;
  private ScoopView view;
  private Document active;

  public ScoopPrint(ScoopView owner) { view = owner; }

  public boolean available() {
    return view != null && view.getContext() instanceof Activity &&
        view.getContext().getPackageManager().hasSystemFeature(
            PackageManager.FEATURE_PRINTING);
  }

  public int present(String title, byte[] pdf, int count) {
    if (active != null)
      return -1;
    if (!available())
      return -2;
    Activity activity = (Activity)view.getContext();
    if (!view.isAttachedToWindow() || activity.isFinishing() ||
        activity.isDestroyed())
      return 0;
    PrintManager manager =
        (PrintManager)activity.getSystemService(Context.PRINT_SERVICE);
    if (manager == null)
      return -2;
    Document next = new Document(title, pdf, count);
    try {
      next.job = manager.print(title, next, null);
    } catch (SecurityException error) {
      return -3;
    } catch (IllegalStateException error) {
      return 0;
    }
    if (next.job == null)
      return 0;
    active = next;
    return 1;
  }

  /**
   * The OS owns the dialog. Cancellation is only a request to an existing job.
   */
  public void cancel() {
    if (active != null)
      active.job.cancel();
  }

  public void close() {
    view = null;
    active = null;
  }

  private static int result(PrintJob job) {
    try {
      switch (job.getInfo().getState()) {
      case PrintJobInfo.STATE_COMPLETED:
        return COMPLETE;
      case PrintJobInfo.STATE_CANCELED:
        return CANCELLED;
      case PrintJobInfo.STATE_FAILED:
        return FAILED;
      case PrintJobInfo.STATE_QUEUED:
      case PrintJobInfo.STATE_STARTED:
      case PrintJobInfo.STATE_BLOCKED:
        return HANDED_OFF;
      default:
        return UNKNOWN;
      }
    } catch (RuntimeException error) {
      return UNKNOWN;
    }
  }

  private final class Document extends PrintDocumentAdapter {
    private final PrintDocumentInfo info;
    private final byte[] pdf;
    private PrintJob job;

    Document(String title, byte[] data, int count) {
      info = new PrintDocumentInfo.Builder(title)
                 .setContentType(PrintDocumentInfo.CONTENT_TYPE_DOCUMENT)
                 .setPageCount(count)
                 .build();
      pdf = data;
    }

    @Override
    public void onLayout(PrintAttributes oldAttributes,
                         PrintAttributes newAttributes,
                         CancellationSignal signal,
                         LayoutResultCallback callback, Bundle extras) {
      if (signal.isCanceled())
        callback.onLayoutCancelled();
      else
        callback.onLayoutFinished(info, false);
    }

    @Override
    public void onWrite(PageRange[] pages, ParcelFileDescriptor destination,
                        CancellationSignal signal,
                        WriteResultCallback callback) {
      // The immutable PDF already contains every page. Report exactly that to
      // the spooler so it can map its requested ranges into the original file.
      new Thread(
          () -> write(pdf, destination, signal, callback), "Scoop PDF writer")
          .start();
    }

    @Override
    public void onFinish() {
      if (active != this)
        return;
      active = null;
      view.send(RESULT, result(job), 0, 0, 0, 0, 0, 0, 0, ScoopPrint.this);
    }
  }

  private static void write(byte[] pdf, ParcelFileDescriptor destination,
                            CancellationSignal signal,
                            PrintDocumentAdapter.WriteResultCallback callback) {
    try (OutputStream stream =
             new ParcelFileDescriptor.AutoCloseOutputStream(destination)) {
      for (int offset = 0; offset < pdf.length;) {
        signal.throwIfCanceled();
        int size = Math.min(65536, pdf.length - offset);
        stream.write(pdf, offset, size);
        offset += size;
      }
    } catch (OperationCanceledException error) {
      callback.onWriteCancelled();
      return;
    } catch (IOException error) {
      if (signal.isCanceled())
        callback.onWriteCancelled();
      else
        callback.onWriteFailed("Cannot write the PDF to the print service.");
      return;
    }
    if (signal.isCanceled())
      callback.onWriteCancelled();
    else
      callback.onWriteFinished(new PageRange[] {PageRange.ALL_PAGES});
  }
}
