#ifndef _LSQ_H
#define _LSQ_H

#include "ns3/ptr.h"
#include "ns3/object.h"
#include "ns3/core-module.h"
#include "ROB.h"

namespace ns3
{
    // forward declaration
    class ROB;

    class LSQ{
    private:

        int MAX_ENTRIES;
        int num_entries;
        int head;
        int tail;
        int entries;

        ROB *m_ROB;

        struct Entry {
            CpuFIFO::ReqMsg req;
            int    robIndex;
            bool   isLoad;
            bool   isStore;
            bool   sentToCache;
            bool   needsMem;   // true if load still must go to memory
            bool   done;       // finished (response or forwarding)
            bool   valid;
        };
        
        void retire();

    public:
        LSQ(int maxEntries, ROB *rob);

        std::vector<Entry> m_entries;
        // void step();
        bool canAccept();
        int allocate(const CpuFIFO::ReqMsg &req, int robIndex);
        void loadFwd(int loadIndex);
        void pushToCache(CpuFIFO *cpuFifo, uint64_t cpuCycle);
        void rxFromCache(CpuFIFO *cpuFifo);
        void step(CpuFIFO *cpuFifo, uint64_t cpuCycle);
        bool empty();
    };

}



#endif