# Bundled build inputs

These files come from [OpenXRay/xray](https://github.com/OpenXRay/xray). This is a snapshot of the headers used by the Xbox 360 Release build. The [manifest](../release/prerequisites.json) pins the original bytes with SHA-256. Preserve each file's notices, encoding and line endings. There are no prebuilt libraries in this folder.

| Local path | Upstream path | Contents and notices |
| --- | --- | --- |
| [boost_1_30_0](boost_1_30_0/) | `SDK/boost_1_30_0/` | 341 headers from Boost 1.30.0. Copyright and permission notices are in the individual headers. |
| [luabind](luabind/) | `SDK/luabind/luabind/` | 63 headers. See [luabind/LICENSE](luabind/LICENSE) and the original notices. |
| [loki](loki/) | `SDK/loki/` | 7 headers. See [loki/LICENSE](loki/LICENSE) and the original notices. |
| [xrMemory_align.cpp](../port/xray-x360/xrCore/xrMemory_align.cpp) | `trunk/xrCore/xrMemory_align.cpp` | Unmodified engine source with its own Microsoft copyright notice. |

The engine [license](../License.txt) and individual third-party notices apply to their respective files. The aligned allocation source identifies Microsoft as its copyright holder. This snapshot includes no separate redistribution grant for that file. Check its terms before publishing.

The Xbox 360 XDK is installed separately. Audio uses the XDK's XAudio2 and X3DAudio interfaces. The build does not use external OpenAL or EAX headers.
