namespace QemuRunner
{
    using System;
    using System.IO;
    using System.IO.Compression;
    using System.Linq;
    using System.Threading.Tasks;

    using Octokit;

    public static class OVMF
    {
        public static async Task UpdateAsync(Settings config, string? sha1 = null)
        {
            Console.WriteLine("Checking for Updates...");
            var client = new GitHubClient(new ProductHeaderValue("QemuRunner"));
            var ovmf = config.OVMFConfiguration!.Value;
            Repository? repo;
            try
            {
                repo = await client.Repository.Get(ovmf.Author, ovmf.Repo);
            }
            catch
            {
                Console.Error.WriteLine("Unable to get repository at this time.");
                return;
            }

            if (repo == null)
            {
                Console.WriteLine("Could not find Repository");
                return;
            }

            var branch = await client.Repository.Branch.Get(repo.Id, ovmf.Branch);
            if (branch == null)
            {
                Console.WriteLine("Could not find Branch");
                return;
            }
            var currentsha = branch.Commit.Sha;

            if (sha1 != null && currentsha != null)
            {
                if (sha1 == currentsha)
                {
                    Console.WriteLine("OVMF is up to date");
                    return;
                }
            }

            Console.WriteLine($"Downloading Version: {repo.UpdatedAt} From {repo.FullName} Commit {currentsha}..");

            var Dir = Directory.GetCurrentDirectory();
            var extractPath = Path.Combine(Dir, $"{ovmf.Repo}_Temp");
            var ovmfPath = Path.Combine(Dir, ovmf.Repo);
            var zipPath = Path.Combine(Dir, $"{ovmf.Repo}.zip");

            if (File.Exists(zipPath))
            {
                File.Delete(zipPath);
            }

            var DownloadTask = client.Repository.Content.GetArchive(repo.Id, ArchiveFormat.Zipball).ContinueWith(zipTask =>
            {
                if (zipTask.IsCompletedSuccessfully)
                {
                    Console.WriteLine("Download Complete.");
                    if (Directory.Exists(ovmfPath))
                    {
                        Directory.Delete(ovmfPath, true);
                    }
                    if (Directory.Exists(extractPath))
                    {
                        Directory.Delete(extractPath, true);
                    }
                    Directory.CreateDirectory(extractPath);
                    System.IO.File.WriteAllBytes(zipPath, zipTask.Result);

                    Console.WriteLine("Extracting...");
                    ZipFile.ExtractToDirectory(zipPath, extractPath, true);
                    Console.WriteLine("Extracted...");
                    // The archive top-level directory name may vary (author_commit or repo_commit).
                    // Search recursively for the expected OVMF bin path and move it to the target location.
                    var moved = false;

                    var directories = Directory.GetDirectories(extractPath);

                    if (directories.Length != 0)
                    {
                        // Match against the directory name, not the full path
                        IEnumerable<string> subset = directories.Where(x =>
                        {
                            return Path.GetFileName(x).StartsWith(ovmf.Author, StringComparison.OrdinalIgnoreCase);
                        });
                        if (subset.Any())
                        {
                            foreach (var d in subset)
                            {
                                if (Directory.Exists(d))
                                {
                                    // Only delete the existing target when we are about to replace it
                                    if (Directory.Exists(ovmfPath))
                                        Directory.Delete(ovmfPath, true);

                                    // Move the matched extracted directory into place. Destination must not exist.
                                    Directory.Move(d, ovmfPath);
                                    moved = true;
                                    break;
                                }
                            }
                        }
                    }

                    if (!moved)
                    {
                        Console.Error.WriteLine("Could not locate OVMF bin directory inside the downloaded archive.");
                    }

                    if (Directory.Exists(ovmfPath))
                    {
                        Console.WriteLine("Writing Version.txt");
                        using var versionFile = File.CreateText(Path.Combine(ovmfPath, "Version.txt"));
                        versionFile.WriteLine(currentsha);
                    }
                }
            });

            await DownloadTask;

            if (!DownloadTask.IsCompletedSuccessfully)
            {
                Console.WriteLine("Failed to download OVMF Repository");

                throw DownloadTask.Exception ?? new Exception("Failed to download OVMF Repository");
            }
        }
    }
}
