"""Build the Xbox script overlay locally. Do not redistribute the resulting game script."""
import argparse
from pathlib import Path

HERE = Path(__file__).resolve().parent


def patch_stats(source: bytes) -> bytes:
    # Private telemetry only. Keep the existing table order for shutdown().
    first = b"function initialize ()"
    append = b"table.insert (stats, t)"
    if (source.count(first) != 1 or source.count(append) != 8
            or b"record_recent_stat" in source or b"local   stats" not in source):
        raise ValueError("Unexpected or already patched game_stats script")
    newline = b"\r\n" if b"\r\n" in source else b"\n"
    helper = newline.join([
        b"local function record_recent_stat(entry)",
        b"    if table.getn(stats) >= 64 then table.remove(stats, 1) end",
        b"    table.insert(stats, entry)",
        b"end", b"", b""])
    return source.replace(first, helper + first).replace(append, b"record_recent_stat(t)")


def patch(source: bytes, *, physics=False) -> bytes:
    # Preserve the locally installed script's encoding and line endings.
    marker = b"function motivator_binder:net_destroy()"
    event = b'xr_logic.issue_event(self.object, st[st.active_scheme], "net_destroy", self.object)'
    remove = b"db.del_obj(self.object)"
    helper_path = HERE / "release.lua"
    if physics:
        marker = b"function generic_physics_binder:net_destroy()"
        event = b'xr_logic.issue_event(self.object, st[st.active_scheme], "net_destroy")'
        remove = b"db.del_sl(self.object)"
        helper_path = HERE / "release_physics.lua"
    if source.count(marker) != 1 or b"release_online_state" in source:
        raise ValueError("Expected one unpatched net_destroy in the selected binder")
    start = source.index(marker)
    end = source.index(b"\nfunction ", start + len(marker))
    body = source[start:end]
    if body.count(remove) != 1 or body.count(event) != 1 or body.index(event) >= body.index(remove):
        raise ValueError("Unexpected order of net_destroy callbacks")
    if physics and b"self.particle:stop()" in body[body.index(remove):]:
        raise ValueError("Particle shutdown must run before scheme cleanup")
    at = start + body.index(remove)
    newline = b"\r\n" if b"\r\n" in source else b"\n"
    helper = helper_path.read_text(encoding="ascii").replace("\n", newline.decode()).encode("ascii")
    call = b"release_online_state(st, self.object)" + newline + b"\t"
    return source[:start] + helper + newline + source[start:at] + call + source[at:]


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="Local original script to patch")
    parser.add_argument("overlay", type=Path, help="Destination gamedata directory")
    args = parser.parse_args()
    name = args.source.name.lower()
    if name not in ("xr_motivator.script", "bind_physic_object.script", "game_stats.script"):
        parser.error("Unknown script name")
    output = args.overlay / "scripts" / name
    original = args.source.read_bytes()
    if name == "game_stats.script":
        data = patch_stats(original)
    else:
        data = patch(original, physics=name == "bind_physic_object.script")
    output.parent.mkdir(exist_ok=True, parents=True)
    if output.exists():
        if output.read_bytes() != data:
            parser.error("Refusing to overwrite an existing script with different contents")
    else:
        with output.open("xb") as stream:
            stream.write(data)
