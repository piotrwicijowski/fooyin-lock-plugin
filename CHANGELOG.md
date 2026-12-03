# Changelog

## [v0.2.0]

- Configure **Lock playback** and **Lock playlists** independently in
  **Settings → Plugins → Session Lock**. The same **Playback → Session Lock**
  toggle applies the selected protections.
- Use playback-only protection to block transport and seeking while still
  editing playlists and the queue. Use playlist-only protection to block
  playlist and queue edits while leaving playback controls and seeking available.
  Actions that affect both are blocked if either protection applies.
- Both protections are on by default, preserving v0.1.0 behavior. The settings
  persist between launches; the session itself still starts unlocked.

## [v0.1.0]

- Initial release with a single lock for playback, seeking, playlists, and the
  queue, with recovery after an unexpected exit.

[v0.2.0]: https://github.com/piotrwicijowski/fooyin-lock-plugin/compare/v0.1.0...v0.2.0
[v0.1.0]: https://github.com/piotrwicijowski/fooyin-lock-plugin/releases/tag/v0.1.0
