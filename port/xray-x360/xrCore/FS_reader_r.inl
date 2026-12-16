// Included by FS.cpp on Windows and by the isolated Xbox P1 reader probe.
// Keep the byte-copy behavior in one source location.
void IReader::r(void *p, int cnt)
{
    VERIFY              (Pos+cnt<=Size);
    CopyMemory          (p,pointer(),cnt);
    advance             (cnt);
#ifdef DEBUG
    BOOL bShow = FALSE;
    if (dynamic_cast<CFileReader*>(this))           bShow = TRUE;
    if (dynamic_cast<CVirtualFileReader*>(this))    bShow = TRUE;
    if (bShow) {
        FS.dwOpenCounter++;
    }
#endif
};
