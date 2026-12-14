using System.Diagnostics;
using System.Text;

using Microsoft.Extensions.Configuration;

namespace QemuRunner
{
    public static partial class Program
    {
        private static Process? qemu = null;
        private static Process? lldb = null;

        [System.Text.RegularExpressions.GeneratedRegex("\\x1B\\[[0-9;?]*[ -/]*[@-~]|\\x1B\\][^\\x07]*\\x07|\\x1B[@-_]", System.Text.RegularExpressions.RegexOptions.Compiled)]
        private static partial System.Text.RegularExpressions.Regex AnsiRegex { get; }

        static async Task<int> Main(string[] args)
        {
            // Early bridge-only mode: if --bridge flag is present, skip updates/config and start the requested server.
            var bridgeArg = args.FirstOrDefault(a => a.StartsWith("--bridge=", StringComparison.OrdinalIgnoreCase));
            if (bridgeArg != null)
            {
                var mode = bridgeArg.Split('=', 2, StringSplitOptions.RemoveEmptyEntries).ElementAtOrDefault(1)?.ToLowerInvariant() ?? string.Empty;
                if (mode == "stdio")
                {
                    int port = 17000;
                    var portArg = args.FirstOrDefault(a => a.StartsWith("--port=", StringComparison.OrdinalIgnoreCase));
                    if (portArg != null && int.TryParse(portArg.Split('=', 2)[1], out var p) && p > 0 && p <= 65535) port = p;
                    var term = QEMU.StartUdpTerminal(port);
                    if (term == null)
                    {
                        Console.WriteLine("Failed to start UDP terminal (Windows-only).");
                        return -1;
                    }
                    Console.Title = $"QemuManager UDP Terminal ({port})";
                    Console.WriteLine($"QemuManager terminal bridge running (UDP 127.0.0.1:{port}). Press Ctrl+C to exit.");
                    Console.CancelKeyPress += (_, __) => term.Dispose();
                    AppDomain.CurrentDomain.ProcessExit += (_, __) => term.Dispose();
                    await Task.Delay(Timeout.InfiniteTimeSpan);
                    return 0;
                }
                else if (mode == "pipes")
                {
                    string pipe = "QemuManagerServer";
                    var pipeArg = args.FirstOrDefault(a => a.StartsWith("--pipe=", StringComparison.OrdinalIgnoreCase));
                    if (pipeArg != null) pipe = pipeArg.Split('=', 2, StringSplitOptions.RemoveEmptyEntries).ElementAtOrDefault(1) ?? pipe;
                    var term = QEMU.StartPipeTerminal(pipe);
                    if (term == null)
                    {
                        Console.WriteLine("Failed to start pipe terminal (Windows-only).");
                        return -1;
                    }
                    Console.Title = $"QemuManager Pipe Terminal ({pipe})";
                    Console.WriteLine($"QemuManager pipe bridge running (\\\\.\\pipe\\{pipe}). Press Ctrl+C to exit.");
                    Console.CancelKeyPress += (_, __) => term.Dispose();
                    AppDomain.CurrentDomain.ProcessExit += (_, __) => term.Dispose();
                    await Task.Delay(Timeout.InfiniteTimeSpan);
                    return 0;
                }
            }
            Settings config;
            string Dir = Path.GetFullPath(Directory.GetCurrentDirectory());
            string SettingsPath = Path.Combine(AppContext.BaseDirectory, "Settings.json");
            if (!File.Exists(SettingsPath))
            {
                SettingsPath = Path.Combine(Dir, "Settings.json");
            }

            if (File.Exists(SettingsPath))
            {
                ConfigurationBuilder builder = new();
                builder.SetBasePath(Path.GetDirectoryName(SettingsPath) ?? Dir);
                builder.AddJsonFile(SettingsPath, false);

                IConfigurationRoot root = builder.Build();

                config = new Settings(root);
            }
            else
            {
                config = new Settings()
                {
                    Architectures = ["x86", "x64", "arm", "arm64"],
                    Configurations = ["debug", "release"],
                    OVMFConfiguration = null,
                };
            }

            Console.Title = "Qemu Virtual Machine Starter Tool";

            // OVMF.UpdateAsync extracts into a folder named after the configured repo.
            string ovmfDirName = config.OVMFConfiguration?.Repo ?? "OVMF";
            string ovmfDir = Path.Combine(Dir, ovmfDirName);

            if (config.OVMFConfiguration.HasValue)
            {
                if (!Directory.Exists(ovmfDir))
                {
                    await OVMF.UpdateAsync(config);
                }

                var verPath = Path.Combine(ovmfDir, "Version.txt");
                string? sha1 = File.Exists(verPath) ? File.ReadLines(verPath).FirstOrDefault() : null;

                if (!string.IsNullOrEmpty(sha1))
                {
                    await OVMF.UpdateAsync(config, sha1);
                }
                else
                {
                    await OVMF.UpdateAsync(config);
                }
            }

            string? architecture = args.Length > 0 ? args[0].ToLower() : null;
            string? configuration = args.Length > 1 ? args[1].ToLower() : null;
            string? imagePath = args.Length > 2 ? Path.GetFullPath(args[2]) : null;

            if (string.IsNullOrEmpty(architecture) || string.IsNullOrEmpty(configuration) || string.IsNullOrEmpty(imagePath))
            {
                Console.WriteLine("Invalid or insufficient arguments. Please provide architecture, configuration, and image path.");
                return -1;
            }

            if (config.Architectures == null || config.Configurations == null || config.Architectures.Count < 1 || config.Configurations.Count < 1)
            {
                Console.WriteLine("Invalid configuration. Please provide valid configurations and architectures in the settings file.");
                return -1;
            }

            if (!config.Architectures.Contains(architecture) || !config.Configurations.Contains(configuration))
            {
                Console.WriteLine("Invalid architecture or configuration.");
                return -1;
            }

            if (!Directory.Exists(imagePath))
            {
                Console.WriteLine("Image path does not exist.");
                return -1;
            }

            GitConfig ovmfconfig = config.OVMFConfiguration!.Value;
            QEMUConfig? qemuConf = config.QemuConfigs!.Find(x => { return x.Architecture == architecture && x.Configuration == configuration; });

            if (qemuConf == null)
            {
                Console.WriteLine("No QEMU configuration found for the specified architecture and configuration.");
                return -1;
            }

            // If DryRun mode is enabled, print the fully resolved command and exit without starting QEMU.
            if (qemuConf.DryRun)
            {
                try
                {
                    var ovmfRootPath = Path.Combine(Dir, ovmfconfig.Repo, ovmfconfig.OVMFBinPath);
                    var ovmfPath = Path.Combine(ovmfRootPath, architecture, configuration);
                    var cmd = QEMU.BuildFullCommand(qemuConf, ovmfPath, imagePath);
                    Console.WriteLine("DRY RUN: Resolved QEMU command:");
                    Console.WriteLine(cmd);
                    // Also write to temp file for convenience
                    QEMU.WriteCommandToTempFile(cmd);
                    return 0;
                }
                catch (Exception ex)
                {
                    Console.WriteLine("Failed to build QEMU command for DryRun:");
                    Console.WriteLine(ex.ToString());
                    return -1;
                }
            }


            AppDomain.CurrentDomain.ProcessExit += (s, e) =>
            {
                qemu?.Kill(true);
                lldb?.Kill(true);
            };

            qemu = QEMU.StartProcess(qemuConf, Path.Combine(ovmfDir, ovmfconfig.OVMFBinPath, architecture, configuration), imagePath);
            // Optionally
            if (qemuConf.EnableLLDB)
            {
                lldb = LLDB.StartProcess(qemuConf);
            }

            if (qemu == null)
            {
                Console.WriteLine("Failed to start QEMU process.");
                return -1;
            }

            qemu.Exited += OnQemuTerminate;
            lldb?.Exited += OnLLDBTerminate;

            try
            {
                if (!qemu.Start())
                {
                    Console.WriteLine("Failed to start QEMU process (Start returned false).");
                    return -1;
                }
            }
            catch (Exception ex)
            {
                Console.WriteLine("Exception while starting QEMU process:");
                Console.WriteLine(ex.ToString());
                return -1;
            }

            using var hostConsoleState = new HostConsoleState();
            hostConsoleState.EnableUtf8AndVirtualTerminal();

            using var cts = new CancellationTokenSource();
            qemu.Exited += (s, e) => cts.Cancel();

            // Create a UTF8 log file for captured output if enabled
            FileStream? logFs = null;
            StreamWriter? logWriter = null;
            if (qemuConf.EnableLogging)
            {
                string logPath = Path.Combine(Directory.GetCurrentDirectory(), $"qemu_{DateTime.Now:yyyyMMdd-HHmmss}.log");
                try
                {
                    logFs = new FileStream(logPath, FileMode.Create, FileAccess.Write, FileShare.Read);
                    logWriter = new StreamWriter(logFs, System.Text.Encoding.UTF8) { AutoFlush = true };
                }
                catch (Exception ex)
                {
                    Console.Error.WriteLine($"Failed to create QEMU serial log: {ex.Message}");
                    logWriter = null;
                    logFs?.Dispose();
                    logFs = null;
                }

                // Perform simple rotation: delete oldest files if more than LogMaxFiles
                try
                {
                    if (qemuConf.LogMaxFiles > 0)
                    {
                        var dir = Directory.GetCurrentDirectory();
                        var files = Directory.GetFiles(dir, "qemu_*.log").OrderByDescending(f => f).ToArray();
                        if (files.Length > qemuConf.LogMaxFiles)
                        {
                            foreach (var f in files.Skip(qemuConf.LogMaxFiles))
                            {
                                try { File.Delete(f); } catch { }
                            }
                        }
                    }
                }
                catch { }
            }

            Task stdoutTask;
            Task stderrTask;
            Stream? hostInputStream = null;
            if (qemuConf.RawStdioMode)
            {
                // stateful ANSI buffer to handle CSI sequences split across reads
                StringBuilder ansiBuffer = new(4096);
                // Raw byte mode: decode with a UTF8 decoder to handle multi-byte sequences across reads
                stdoutTask = Task.Run(async () =>
                {
                    var buffer = new byte[4096];
                    var decoder = System.Text.Encoding.UTF8.GetDecoder();
                    var charBuf = new char[4096];
                    var stream = qemu.StandardOutput.BaseStream;
                    try
                    {
                        while (!cts.IsCancellationRequested)
                        {
                            int read = await stream.ReadAsync(buffer, cts.Token).ConfigureAwait(false);
                            if (read == 0) break;
                            // If logging raw, write a hex dump header for this read so we can inspect boundaries
                            if (logWriter != null && qemuConf.EnableRawLogging)
                            {
                                try
                                {
                                    var hex = BitConverter.ToString(buffer, 0, read).Replace('-', ' ');
                                    await logWriter.WriteLineAsync($"--RAW-READ-START len={read} hex={hex}").ConfigureAwait(false);
                                }
                                catch { }
                            }
                            int chars = decoder.GetChars(buffer, 0, read, charBuf, 0, false);
                            var s = new string(charBuf, 0, chars);

                            // Prepend any buffered ANSI prefix from previous partial read
                            if (ansiBuffer.Length > 0)
                            {
                                s = ansiBuffer.ToString() + s;
                                ansiBuffer.Clear();
                            }

                            // If the string ends with an ESC followed by '[' and digits but no final byte, buffer it
                            // Simple heuristic: if the string contains an ESC and the last char is not in the range '@'..'~', buffer tail
                            int escIdx = s.LastIndexOf('\u001B');
                            if (escIdx >= 0)
                            {
                                int tailLen = s.Length - escIdx;
                                if (tailLen > 0)
                                {
                                    // check if this tail likely is an incomplete CSI (starts with ESC[)
                                    if (tailLen >= 2 && s[escIdx + 1] == '[')
                                    {
                                        // find if final byte present
                                        bool hasFinal = false;
                                        for (int j = escIdx + 2; j < s.Length; j++)
                                        {
                                            char ch = s[j];
                                            if (ch is >= '@' and <= '~') { hasFinal = true; break; }
                                        }
                                        if (!hasFinal)
                                        {
                                            // buffer the tail
                                            ansiBuffer.Append(s, escIdx, s.Length - escIdx);
                                            s = s[..escIdx];
                                        }
                                    }
                                }
                            }

                            Console.Out.Write(s);
                            Console.Out.Flush();
                            if (logWriter != null)
                            {
                                var write = qemuConf.StripAnsiSequences ? StripAnsiSequences(s) : s;
                                await logWriter.WriteAsync(write).ConfigureAwait(false);
                                if (qemuConf.EnableRawLogging)
                                {
                                    try { await logWriter.WriteLineAsync("--RAW-READ-END").ConfigureAwait(false); } catch { }
                                }
                            }
                        }
                        int remaining = decoder.GetChars([], 0, 0, charBuf, 0, true);
                        if (remaining > 0)
                        {
                            var s = new string(charBuf, 0, remaining);
                            Console.Out.Write(s);
                            Console.Out.Flush();
                            if (logWriter != null)
                            {
                                var write = qemuConf.StripAnsiSequences ? StripAnsiSequences(s) : s;
                                await logWriter.WriteAsync(write).ConfigureAwait(false);
                            }
                        }
                    }
                    catch (OperationCanceledException) { }
                    catch (Exception ex)
                    {
                        Console.Error.WriteLine($"Error reading QEMU stdout: {ex.Message}");
                    }
                }, cts.Token);

                stderrTask = Task.Run(async () =>
            {
                var buffer = new byte[4096];
                var decoder = System.Text.Encoding.UTF8.GetDecoder();
                var charBuf = new char[4096];
                var stream = qemu.StandardError.BaseStream;
                try
                {
                    while (!cts.IsCancellationRequested)
                    {
                        int read = await stream.ReadAsync(buffer, cts.Token).ConfigureAwait(false);
                        if (read == 0) break;
                        if (logWriter != null && qemuConf.EnableRawLogging)
                        {
                            try
                            {
                                var hex = BitConverter.ToString(buffer, 0, read).Replace('-', ' ');
                                await logWriter.WriteLineAsync($"--RAW-ERR-READ-START len={read} hex={hex}").ConfigureAwait(false);
                            }
                            catch { }
                        }
                        int chars = decoder.GetChars(buffer, 0, read, charBuf, 0, false);
                        var s = new string(charBuf, 0, chars);

                        if (ansiBuffer.Length > 0)
                        {
                            s = ansiBuffer.ToString() + s;
                            ansiBuffer.Clear();
                        }

                        int escIdxErr = s.LastIndexOf('\u001B');
                        if (escIdxErr >= 0)
                        {
                            int tailLen = s.Length - escIdxErr;
                            if (tailLen > 0 && escIdxErr + 1 < s.Length && s[escIdxErr + 1] == '[')
                            {
                                bool hasFinal = false;
                                for (int j = escIdxErr + 2; j < s.Length; j++)
                                {
                                    char ch = s[j];
                                    if (ch is >= '@' and <= '~') { hasFinal = true; break; }
                                }
                                if (!hasFinal)
                                {
                                    ansiBuffer.Append(s, escIdxErr, s.Length - escIdxErr);
                                    s = s[..escIdxErr];
                                }
                            }
                        }

                        Console.Error.Write(s);
                        Console.Error.Flush();
                        if (logWriter != null)
                        {
                            var write = qemuConf.StripAnsiSequences ? StripAnsiSequences(s) : s;
                            await logWriter.WriteAsync(write).ConfigureAwait(false);
                            if (qemuConf.EnableRawLogging)
                            {
                                try { await logWriter.WriteLineAsync("--RAW-ERR-READ-END").ConfigureAwait(false); } catch { }
                            }
                        }
                    }
                    int remaining = decoder.GetChars([], 0, 0, charBuf, 0, true);
                    if (remaining > 0)
                    {
                        var s = new string(charBuf, 0, remaining);
                        Console.Error.Write(s);
                        Console.Error.Flush();
                        if (logWriter != null)
                        {
                            var write = qemuConf.StripAnsiSequences ? StripAnsiSequences(s) : s;
                            await logWriter.WriteAsync(write).ConfigureAwait(false);
                        }
                    }
                }
                catch (OperationCanceledException) { }
                catch (Exception ex)
                {
                    Console.Error.WriteLine($"Error reading QEMU stderr: {ex.Message}");
                }
            }, cts.Token);

                Task stdinTask = Task.CompletedTask;
                if (qemuConf.SerialTarget == QEMUConfig.SerialTargetType.Stdio)
                {
                    if (!Console.IsInputRedirected)
                    {
                        stdinTask = Task.Run(async () =>
                        {
                            var outStream = qemu.StandardInput.BaseStream;
                            var encoder = Console.InputEncoding.GetEncoder();
                            var inputCharacter = new char[1];
                            var encodedInput = new byte[8];
                            try
                            {
                                while (!cts.IsCancellationRequested && !qemu.HasExited)
                                {
                                    if (!Console.KeyAvailable)
                                    {
                                        await Task.Delay(10, cts.Token).ConfigureAwait(false);
                                        continue;
                                    }

                                    inputCharacter[0] = Console.ReadKey(intercept: true).KeyChar;
                                    if (inputCharacter[0] == '\0') continue;
                                    int byteCount = encoder.GetBytes(inputCharacter, 0, 1, encodedInput, 0, false);
                                    if (byteCount == 0) continue;
                                    await outStream.WriteAsync(encodedInput.AsMemory(0, byteCount), cts.Token).ConfigureAwait(false);
                                    await outStream.FlushAsync(cts.Token).ConfigureAwait(false);
                                }
                            }
                            catch (OperationCanceledException) when (cts.IsCancellationRequested) { }
                            catch (IOException) when (cts.IsCancellationRequested || qemu.HasExited) { }
                            catch (ObjectDisposedException) when (cts.IsCancellationRequested || qemu.HasExited) { }
                            catch (Exception ex)
                            {
                                Console.Error.WriteLine($"Error forwarding host serial input: {ex.Message}");
                            }
                        }, cts.Token);
                    }
                    else
                    {
                        var inputStream = Console.OpenStandardInput();
                        hostInputStream = inputStream;
                        var inputHandle = OperatingSystem.IsWindows()
                            ? NativeMethods.GetStdHandle(NativeMethods.STD_INPUT_HANDLE) : IntPtr.Zero;
                        bool inputIsPipe = OperatingSystem.IsWindows() &&
                            NativeMethods.GetFileType(inputHandle) == NativeMethods.FILE_TYPE_PIPE;
                        stdinTask = Task.Run(async () =>
                        {
                            var outStream = qemu.StandardInput.BaseStream;
                            var buffer = new byte[1024];
                            try
                            {
                                while (!cts.IsCancellationRequested && !qemu.HasExited)
                                {
                                    int read;
                                    if (inputIsPipe)
                                    {
                                        if (!NativeMethods.PeekNamedPipe(inputHandle, IntPtr.Zero, 0, IntPtr.Zero,
                                            out uint availableBytes, IntPtr.Zero))
                                        {
                                            int error = System.Runtime.InteropServices.Marshal.GetLastWin32Error();
                                            if (error is NativeMethods.ERROR_BROKEN_PIPE or NativeMethods.ERROR_NO_DATA) break;
                                            throw new System.ComponentModel.Win32Exception(error,
                                                "Failed to inspect redirected host serial input.");
                                        }
                                        if (availableBytes == 0)
                                        {
                                            await Task.Delay(10, cts.Token).ConfigureAwait(false);
                                            continue;
                                        }
                                        int readCapacity = (int)Math.Min((uint)buffer.Length, availableBytes);
                                        read = await inputStream.ReadAsync(buffer.AsMemory(0, readCapacity), cts.Token)
                                            .ConfigureAwait(false);
                                    }
                                    else
                                    {
                                        read = await inputStream.ReadAsync(buffer, cts.Token).ConfigureAwait(false);
                                    }

                                    if (read == 0) break;
                                    await outStream.WriteAsync(buffer.AsMemory(0, read), cts.Token).ConfigureAwait(false);
                                    await outStream.FlushAsync(cts.Token).ConfigureAwait(false);
                                }
                            }
                            catch (OperationCanceledException) when (cts.IsCancellationRequested) { }
                            catch (IOException) when (cts.IsCancellationRequested || qemu.HasExited) { }
                            catch (ObjectDisposedException) when (cts.IsCancellationRequested || qemu.HasExited) { }
                            catch (Exception ex)
                            {
                                Console.Error.WriteLine($"Error forwarding host serial input: {ex.Message}");
                            }
                        }, cts.Token);
                    }
                }

                // Start LLDB after QEMU is running
                lldb?.Start();

                // Wait for QEMU exit, then cancel and wait for tasks to finish
                try
                {
                    while (!qemu.HasExited && !QemuExitCalled && !cts.IsCancellationRequested)
                    {
                        await Task.Delay(200, cts.Token).ConfigureAwait(false);
                    }
                }
                catch (OperationCanceledException) { }
                finally
                {
                    cts.Cancel();
                    try { hostInputStream?.Dispose(); }
                    catch (Exception ex)
                    {
                        Console.Error.WriteLine($"Error closing host serial input: {ex.Message}");
                    }
                    try
                    {
                        await Task.WhenAll([stdoutTask, stderrTask, stdinTask])
                            .WaitAsync(TimeSpan.FromSeconds(2)).ConfigureAwait(false);
                    }
                    catch (TimeoutException ex)
                    {
                        Console.Error.WriteLine($"QEMU stream forwarding did not stop after cancellation: {ex.Message}");
                    }
                    catch (OperationCanceledException) { }
                    if (logWriter != null) { try { logWriter.Flush(); logWriter.Dispose(); } catch { } }
                    if (logFs != null) { try { logFs.Dispose(); } catch { } }
                }
                while (!QemuExitCalled && !LLDBExitCalled)
                {
                    Thread.Yield();
                }
            }
            return qemu.ExitCode;
        }

        private static bool QemuExitCalled = false;
        private static bool LLDBExitCalled = false;
        private static void OnQemuTerminate(object? sender, EventArgs e)
        {
            if (QemuExitCalled) return;

            QemuExitCalled = true;
            if (qemu is null) return;
            if (lldb is null)
            {
                LLDBExitCalled = true;
                return;
            }

            if (!lldb.HasExited)
            {
                lldb.Kill(true);
            }
        }

        private static void OnLLDBTerminate(object? sender, EventArgs e)
        {
            if (LLDBExitCalled) return;
            LLDBExitCalled = true;

            if (lldb is null) return;
            if (qemu is null) return;

            if (!qemu.HasExited)
            {
                qemu.Kill(true);
            }
        }

        private sealed class HostConsoleState : IDisposable
        {
            private readonly System.Text.Encoding _inputEncoding = Console.InputEncoding;
            private readonly System.Text.Encoding _outputEncoding = Console.OutputEncoding;
            private IntPtr _outputHandle;
            private uint _originalOutputMode;
            private bool _consoleModeChanged;

            public void EnableUtf8AndVirtualTerminal()
            {
                if (OperatingSystem.IsWindows())
                {
                    _outputHandle = NativeMethods.GetStdHandle(NativeMethods.STD_OUTPUT_HANDLE);
                    if (NativeMethods.GetConsoleMode(_outputHandle, out _originalOutputMode))
                    {
                        uint requestedMode = _originalOutputMode |
                            NativeMethods.ENABLE_VIRTUAL_TERMINAL_PROCESSING |
                            NativeMethods.DISABLE_NEWLINE_AUTO_RETURN;
                        _consoleModeChanged = requestedMode != _originalOutputMode &&
                            NativeMethods.SetConsoleMode(_outputHandle, requestedMode);
                    }
                }

                Console.OutputEncoding = System.Text.Encoding.UTF8;
                Console.InputEncoding = System.Text.Encoding.UTF8;
            }

            public void Dispose()
            {
                try
                {
                    if (_consoleModeChanged && !NativeMethods.SetConsoleMode(_outputHandle, _originalOutputMode))
                    {
                        throw new System.ComponentModel.Win32Exception(
                            System.Runtime.InteropServices.Marshal.GetLastWin32Error(),
                            "Failed to restore the host console mode.");
                    }
                }
                finally
                {
                    try { Console.InputEncoding = _inputEncoding; }
                    finally { Console.OutputEncoding = _outputEncoding; }
                }
            }
        }

        private static string StripAnsiSequences(string input)
        {
            if (string.IsNullOrEmpty(input)) return input;
            return AnsiRegex.Replace(input, string.Empty);
        }

        internal static partial class NativeMethods
        {
            public const int STD_OUTPUT_HANDLE = -11;
            public const int STD_INPUT_HANDLE = -10;
            public const uint FILE_TYPE_PIPE = 3;
            public const int ERROR_BROKEN_PIPE = 109;
            public const int ERROR_NO_DATA = 232;
            public const uint ENABLE_VIRTUAL_TERMINAL_PROCESSING = 0x0004;
            public const uint DISABLE_NEWLINE_AUTO_RETURN = 0x0008;

            [System.Runtime.InteropServices.LibraryImport("kernel32.dll", EntryPoint = "GetStdHandle", SetLastError = true)]
            public static partial IntPtr GetStdHandle(int nStdHandle);

            [System.Runtime.InteropServices.LibraryImport("kernel32.dll", EntryPoint = "GetConsoleMode", SetLastError = true)]
            [return: System.Runtime.InteropServices.MarshalAs(System.Runtime.InteropServices.UnmanagedType.Bool)]
            public static partial bool GetConsoleMode(IntPtr hConsoleHandle, out uint lpMode);

            [System.Runtime.InteropServices.LibraryImport("kernel32.dll", EntryPoint = "GetFileType", SetLastError = true)]
            public static partial uint GetFileType(IntPtr hFile);

            [System.Runtime.InteropServices.LibraryImport("kernel32.dll", EntryPoint = "PeekNamedPipe", SetLastError = true)]
            [return: System.Runtime.InteropServices.MarshalAs(System.Runtime.InteropServices.UnmanagedType.Bool)]
            public static partial bool PeekNamedPipe(IntPtr hNamedPipe, IntPtr lpBuffer, uint nBufferSize,
                IntPtr lpBytesRead, out uint lpTotalBytesAvail, IntPtr lpBytesLeftThisMessage);

            [System.Runtime.InteropServices.LibraryImport("kernel32.dll", EntryPoint = "SetConsoleMode", SetLastError = true)]
            [return: System.Runtime.InteropServices.MarshalAs(System.Runtime.InteropServices.UnmanagedType.Bool)]
            public static partial bool SetConsoleMode(IntPtr hConsoleHandle, uint dwMode);
        }
    }
}

