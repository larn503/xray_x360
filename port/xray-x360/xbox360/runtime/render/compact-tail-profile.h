#pragma once

namespace compact_tail {
    enum Field { Opened, Headers, Uploaded, Stock, Checked, Different, Bytes, Saved, Count };
}

extern "C" void xr_compact_tail_config(unsigned mode);
extern "C" void xr_compact_tail_snapshot(u64 (&out)[compact_tail::Count]);
