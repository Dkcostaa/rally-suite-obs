# Security

## Reporting a problem
Email **dkcostaa@gmail.com** with "Rally Suite security" in the subject. Please don't open a public issue for security problems.
We reply within 3 business days. See also https://costachat.gg/security.

## Official downloads
Only download Rally Suite from this repository's **Releases** page, or from the link on costachat.gg.
Every release lists a SHA-256 checksum. Compare it before installing. Anything else claiming to be Rally Suite isn't ours.

## What the plugin does and doesn't do
- Stream keys stay on your computer, in OBS's own settings folder. The plugin never sends them to Rally.
- The plugin makes one network request: once a day it reads the latest version number from this repo's public
  Releases page (api.github.com), over HTTPS with normal certificate checks. It sends nothing about you, never
  downloads or installs anything, and can be turned off in the dock's Docks tab.
- The plugin opens no network ports, runs no other programs and doesn't update itself.
- The full threat model is in the Rally project docs. Reports that break any of the promises above are treated as critical.
