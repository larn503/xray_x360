#pragma once
// A previous-generation range stays valid until a new write claims its page.
// GPU work submitted from the remaining suffix must finish before later writes
// can claim those pages. Current-generation writes are append-only.
struct BankTail {
    unsigned retired, firstPending;
    void reset(){retired=0; firstPending=~0u;}
    bool contains(unsigned current,unsigned generation,unsigned start) const {
        return current>1 && generation==current-1 && start>=retired;
    }
    void submitted(unsigned start){if(start<firstPending)firstPending=start;}
    bool claim(unsigned end){
        if(end<=retired)return false;
        const unsigned page=256*1024;
        retired=(end+page-1)&~(page-1);
        if(firstPending>=retired)return false;
        firstPending=~0u;
        return true;
    }
};
