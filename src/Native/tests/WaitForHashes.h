// Disposable hosts need a stable snapshot before checking or rotating the log.
static bool WaitForHashes()
{
    for (int i = 0; i < 5000; ++i)
    {
        {
            std::lock_guard<std::mutex> lock(NativeFileHashes::mutex);
            if ((!g_sessionLog || NativeGraphicsMods::snapshots) && !NativeFileHashes::running) return NativeFileHashes::next == NativeFileHashes::paths.size();
        }
        Sleep(1);
    }
    return false;
}
