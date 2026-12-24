import { common } from '@kit.AbilityKit';
import { BusinessError, print } from '@kit.BasicServicesKit';
import { fileIo as fs, fileUri } from '@kit.CoreFileKit';
import { util } from '@kit.ArkTS';

type Report = (token: number, status: number) => void;
export type PrintDispatcher = (token: number, bytes?: ArrayBuffer) => void;

enum Status {
  Blocked = 0,
  Succeeded = 1,
  Cancelled = 2,
  Failed = 3,
  Denied = 4,
  Unsupported = 5,
  WriteFailed = 6,
  Indeterminate = 7
}

async function writePrivatePdf(path: string, bytes: ArrayBuffer): Promise<boolean> {
  try {
    const file = await fs.open(path, fs.OpenMode.CREATE | fs.OpenMode.WRITE_ONLY |
      fs.OpenMode.TRUNC | fs.OpenMode.NOFOLLOW);
    try {
      let offset = 0;
      while (offset < bytes.byteLength) {
        const part = bytes.slice(offset, Math.min(offset + 1024 * 1024, bytes.byteLength));
        const written = await fs.write(file.fd, part);
        if (written <= 0 || written > part.byteLength) { return false; }
        offset += written;
      }
    } finally {
      await fs.close(file);
    }
    return true;
  } catch (_) {
    return false;
  }
}

class Request {
  readonly token: number;
  private report?: Report;
  private path: string = '';
  private task?: print.PrintTask;
  private done: boolean = false;
  private revoked: boolean = false;

  constructor(token: number, report: Report) {
    this.token = token;
    this.report = report;
  }

  cancel(): void {
    // PrintTask exposes events only. Once print() starts, cancellation is a
    // system UI action. Keep observing the task and retain the source.
    this.revoked = true;
  }

  disconnect(): void {
    this.cancel();
    this.report = undefined;
  }

  private onBlock = (): void => { this.report?.(this.token, Status.Blocked); };
  private onSuccess = (): void => { this.finish(Status.Succeeded, true); };
  private onFailure = (): void => { this.finish(Status.Failed, true); };
  private onCancel = (): void => { this.finish(Status.Cancelled, true); };

  private finish(status: Status, remove: boolean): void {
    if (this.done) { return; }
    this.done = true;
    const notify = this.report;
    this.report = undefined;
    const task = this.task;
    this.task = undefined;
    if (task) {
      try { task.off('block', this.onBlock); } catch (_) {}
      try { task.off('succeed', this.onSuccess); } catch (_) {}
      try { task.off('fail', this.onFailure); } catch (_) {}
      try { task.off('cancel', this.onCancel); } catch (_) {}
    }
    if (remove && this.path.length > 0) {
      try { fs.unlink(this.path).catch(() => {}); } catch (_) {}
    }
    notify?.(this.token, status);
  }

  async start(context: common.UIAbilityContext, bytes: ArrayBuffer): Promise<void> {
    if (!canIUse('SystemCapability.Print.PrintFramework')) {
      this.finish(Status.Unsupported, true);
      return;
    }
    let uri: string;
    try {
      this.path = context.filesDir + '/scoop-print-' + util.generateRandomUUID() + '.pdf';
      if (!await writePrivatePdf(this.path, bytes)) {
        this.finish(Status.WriteFailed, true);
        return;
      }
      uri = fileUri.getUriFromPath(this.path);
    } catch (_) {
      this.finish(Status.WriteFailed, true);
      return;
    }
    if (this.revoked) {
      this.finish(Status.Cancelled, true);
      return;
    }
    try {
      this.task = await print.print([uri], context);
    } catch (error) {
      const code = (error as BusinessError).code;
      if (code === 201) { this.finish(Status.Denied, true); }
      else if (code === 401) { this.finish(Status.Failed, true); }
      else { this.finish(Status.Indeterminate, false); }
      return;
    }
    try {
      // Promise resolution only creates a PrintTask. Blocked is recoverable.
      this.task.on('succeed', this.onSuccess);
      this.task.on('fail', this.onFailure);
      this.task.on('cancel', this.onCancel);
      this.task.on('block', this.onBlock);
    } catch (_) {
      // A missing observer does not prove the spooler has consumed the file.
      this.finish(Status.Indeterminate, false);
    }
  }
}

// Create a separate instance for each connected scene. No static Ability context.
export class PrintBridge {
  private context?: common.UIAbilityContext;
  private status?: Report;
  private active?: Request;

  constructor(context: common.UIAbilityContext, status: Report) {
    this.context = context;
    this.status = status;
  }

  readonly dispatch: PrintDispatcher = (token: number, bytes?: ArrayBuffer): void => {
    if (bytes === undefined) {
      if (this.active?.token === token) { this.active?.cancel(); }
      return;
    }
    const context = this.context;
    if (!context || this.active) {
      throw new Error('Scene is not available for printing');
    }
    const request = new Request(token, (value: number, code: number) => {
      if (this.active?.token !== value) { return; }
      if (code !== Status.Blocked) { this.active = undefined; }
      this.status?.(value, code);
    });
    this.active = request;
    // Return to the NAPI caller before any status can reach the Scoop scene.
    Promise.resolve().then(() => request.start(context, bytes)).catch(() => {
      if (this.active?.token === token) {
        this.active = undefined;
        this.status?.(token, Status.Indeterminate);
      }
    });
  };

  close(): void {
    this.active?.disconnect();
    this.active = undefined;
    this.context = undefined;
    this.status = undefined;
  }
}
