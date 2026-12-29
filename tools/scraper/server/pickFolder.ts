import { spawn } from 'node:child_process';
import { existsSync, statSync } from 'node:fs';
import path from 'node:path';

export interface PickFolderOptions {
  initialDir?: string;
  title?: string;
}

interface CommandResult {
  code: number | null;
  stdout: string;
  stderr: string;
}

function runCommand(
  bin: string,
  args: string[],
  env?: NodeJS.ProcessEnv
): Promise<CommandResult> {
  return new Promise((resolve, reject) => {
    let stdout = '';
    let stderr = '';
    let settled = false;
    try {
      const child = spawn(bin, args, {
        stdio: ['ignore', 'pipe', 'pipe'],
        shell: false,
        windowsHide: true,
        env: env ?? process.env
      });
      child.stdout.setEncoding('utf8');
      child.stderr.setEncoding('utf8');
      child.stdout.on('data', (chunk: string) => {
        stdout += chunk;
      });
      child.stderr.on('data', (chunk: string) => {
        stderr += chunk;
      });
      child.once('error', (err) => {
        if (settled) return;
        settled = true;
        reject(err);
      });
      child.once('close', (code) => {
        if (settled) return;
        settled = true;
        resolve({ code, stdout: stdout.trim(), stderr: stderr.trim() });
      });
    } catch (err) {
      if (settled) return;
      settled = true;
      reject(err);
    }
  });
}

function normalizeInitialDir(input?: string): string {
  const trimmed = input?.trim() ?? '';
  if (!trimmed) return '';
  try {
    const resolved = path.resolve(trimmed);
    if (existsSync(resolved) && statSync(resolved).isDirectory()) {
      return resolved;
    }
  } catch {
    return '';
  }
  return '';
}

const WINDOWS_PICKER_SCRIPT = `
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$ErrorActionPreference = 'Stop'
$title = $env:SGBA_DIALOG_TITLE
if ([string]::IsNullOrWhiteSpace($title)) { $title = 'Selecione a pasta de ROMs GBA' }
$initial = $env:SGBA_INITIAL_DIR

$cs = @'
using System;
using System.Runtime.InteropServices;

public static class SgbaFolderPicker {
    [ComImport, Guid("DC1C5A9C-E88A-4dde-A5A1-60F82A20AEF7")]
    private class FileOpenDialogClass { }

    [ComImport, Guid("d57c7288-d4ad-4768-be02-9d969532d960"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface IFileOpenDialog {
        [PreserveSig] uint Show(IntPtr parent);
        void SetFileTypes();
        void SetFileTypeIndex(uint iFileType);
        void GetFileTypeIndex(out uint piFileType);
        void Advise();
        void Unadvise();
        void SetOptions(uint fos);
        void GetOptions(out uint pfos);
        void SetDefaultFolder(IShellItem psi);
        void SetFolder(IShellItem psi);
        void GetFolder(out IShellItem ppsi);
        void GetCurrentSelection(out IShellItem ppsi);
        void SetFileName([MarshalAs(UnmanagedType.LPWStr)] string pszName);
        void GetFileName([MarshalAs(UnmanagedType.LPWStr)] out string pszName);
        void SetTitle([MarshalAs(UnmanagedType.LPWStr)] string pszTitle);
        void SetOkButtonLabel([MarshalAs(UnmanagedType.LPWStr)] string pszText);
        void SetFileNameLabel([MarshalAs(UnmanagedType.LPWStr)] string pszLabel);
        void GetResult(out IShellItem ppsi);
    }

    [ComImport, Guid("43826d1e-e718-42ee-bc55-a1e261c37bfe"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    private interface IShellItem {
        void BindToHandler();
        void GetParent();
        void GetDisplayName(uint sigdnName, out IntPtr ppszName);
        void GetAttributes();
        void Compare();
    }

    [DllImport("shell32.dll", CharSet = CharSet.Unicode, PreserveSig = false)]
    private static extern void SHCreateItemFromParsingName(
        string pszPath,
        IntPtr pbc,
        ref Guid riid,
        out IShellItem ppv
    );

    public static string Pick(string title, string initialDir) {
        IFileOpenDialog dialog = (IFileOpenDialog)new FileOpenDialogClass();
        uint options;
        dialog.GetOptions(out options);
        // FOS_PICKFOLDERS (0x20) | FOS_FORCEFILESYSTEM (0x40) | FOS_NOCHANGEDIR (0x08) | FOS_PATHMUSTEXIST (0x800)
        dialog.SetOptions(options | 0x20u | 0x40u | 0x08u | 0x800u);
        dialog.SetTitle(title);

        if (!string.IsNullOrWhiteSpace(initialDir)) {
            try {
                Guid shellItemGuid = typeof(IShellItem).GUID;
                IShellItem item;
                SHCreateItemFromParsingName(initialDir, IntPtr.Zero, ref shellItemGuid, out item);
                dialog.SetFolder(item);
            } catch { }
        }

        uint hr = dialog.Show(IntPtr.Zero);
        if (hr != 0u) return null;

        IShellItem result;
        dialog.GetResult(out result);
        IntPtr ptr;
        result.GetDisplayName(0x80058000u, out ptr); // SIGDN_FILESYSPATH
        try {
            return Marshal.PtrToStringUni(ptr);
        } finally {
            Marshal.FreeCoTaskMem(ptr);
        }
    }
}
'@

try {
    Add-Type -TypeDefinition $cs -Language CSharp
    $picked = [SgbaFolderPicker]::Pick($title, $initial)
    if ($null -ne $picked) { [Console]::Write($picked) }
    exit 0
} catch {
    Add-Type -AssemblyName System.Windows.Forms
    $dlg = New-Object System.Windows.Forms.FolderBrowserDialog
    $dlg.Description = $title
    $dlg.ShowNewFolderButton = $false
    if (![string]::IsNullOrWhiteSpace($initial)) {
        $dlg.SelectedPath = $initial
    }
    $owner = New-Object System.Windows.Forms.Form
    $owner.TopMost = $true
    $result = $dlg.ShowDialog($owner)
    $owner.Dispose()
    if ($result -eq [System.Windows.Forms.DialogResult]::OK) {
        [Console]::Write($dlg.SelectedPath)
    }
    exit 0
}
`.trim();

/**
 * Opens the native OS folder picker dialog and returns the selected absolute directory path,
 * or null if the user canceled the dialog.
 */
export async function pickFolderNative(opts: PickFolderOptions = {}): Promise<string | null> {
  const title = opts.title ?? 'Selecione a pasta de ROMs GBA (ShadowGBA/roms/gba)';
  const initialDir = normalizeInitialDir(opts.initialDir);
  const env: NodeJS.ProcessEnv = {
    ...process.env,
    SGBA_DIALOG_TITLE: title,
    SGBA_INITIAL_DIR: initialDir
  };

  if (process.platform === 'win32') {
    const encoded = Buffer.from(WINDOWS_PICKER_SCRIPT, 'utf16le').toString('base64');
    const res = await runCommand(
      'powershell.exe',
      ['-NoProfile', '-STA', '-NonInteractive', '-EncodedCommand', encoded],
      env
    );
    if (res.code !== 0) {
      throw new Error(res.stderr || `Seletor de pasta falhou (exit ${res.code}).`);
    }
    return res.stdout || null;
  }

  if (process.platform === 'darwin') {
    const script = initialDir
      ? 'POSIX path of (choose folder with prompt (system attribute "SGBA_DIALOG_TITLE") default location (POSIX file (system attribute "SGBA_INITIAL_DIR")))'
      : 'POSIX path of (choose folder with prompt (system attribute "SGBA_DIALOG_TITLE"))';
    const res = await runCommand('osascript', ['-e', script], env);
    if (res.code === 0) return res.stdout || null;
    if (res.stderr.includes('-128') || /cancel/i.test(res.stderr)) return null;
    throw new Error(res.stderr || `Seletor de pasta falhou (exit ${res.code}).`);
  }

  // Linux: prefer zenity, fallback to kdialog.
  const zenityArgs = ['--file-selection', '--directory', `--title=${title}`];
  if (initialDir) {
    zenityArgs.push(`--filename=${initialDir.endsWith(path.sep) ? initialDir : initialDir + path.sep}`);
  }
  try {
    const res = await runCommand('zenity', zenityArgs, env);
    if (res.code === 0) return res.stdout || null;
    if (res.code === 1 && !res.stderr) return null;
    throw new Error(res.stderr || `zenity falhou (exit ${res.code}).`);
  } catch (err) {
    const code = (err as NodeJS.ErrnoException)?.code;
    if (code !== 'ENOENT') throw err;
  }

  const kdialogArgs = ['--getexistingdirectory', initialDir || process.env.HOME || '/', '--title', title];
  const res = await runCommand('kdialog', kdialogArgs, env);
  if (res.code === 0) return res.stdout || null;
  if (res.code === 1 && !res.stderr) return null;
  throw new Error(res.stderr || `kdialog falhou (exit ${res.code}).`);
}
