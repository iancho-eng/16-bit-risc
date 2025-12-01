#ifndef _ROB_H
#define _ROB_H

#include "ns3/ptr.h"
#include "ns3/object.h"
#include "ns3/core-module.h"

#include "MemTemplate.h"

namespace ns3{

    class ROB{
    private:
        int MAX_ENTRIES;
        int num_entries;
        int IPC;
        int head;
        int tail;

        struct Entry {
            CpuFIFO::ReqMsg req;
            bool valid;
        };

        void retire();
        
    public:

        ROB(int maxEntries, int IPC);

        std::vector<Entry> m_entries;

        void commit(int robIndex);
        bool empty();
        void step();
        bool canAccept();
        int allocate(const CpuFIFO::ReqMsg &req);
        void retire();
    };

}


#endif