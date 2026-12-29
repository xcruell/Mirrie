# "Open with Mirrie" in Skerry

What Mirrie offers, so that Skerry can show an entry in its menu. The entry itself belongs to Skerry.

## Calling Mirrie

```text
Mirrie.exe [--] <file, folder or playlist>...
```

- Everything is a path. There are no options, and `--` in front is allowed.
- Paths with spaces, umlauts and more than 260 characters work. Relative paths count from the current folder.
- The songs take the place of the queue, and the first one plays at once. Folders bring along the folders below.
- If Mirrie is running already, they play there, and the second start ends at once. Calls that follow within a second
  belong together, because Windows starts a program once for each selected file.
- Songs that cannot be read are skipped and named in a notice. The exit code says nothing about them.

## Which files

`.mp3`, `.m4a`, `.aac`, `.wav`, `.flac`, `.ogg` and `.wma`, and playlists as `.m3u8` and `.m3u`, in any case. Several selected files
are passed in one call. Mirrie never changes any of them.

## Finding Mirrie

Mirrie writes its path for the current user, only if the user turns that on under "About Mirrie" in the settings:

```text
HKCU\Software\Microsoft\Windows\CurrentVersion\App Paths\Mirrie.exe
    (Default) = full path of the program that the user starts
```

- No administrator rights are needed.
- Turning it off removes the key again. Nothing else is written.
- Skerry shows the entry only if the key exists and the file in it exists as well.
- `ProgramRegistration` in Slipway does this, for all programs of the family.
