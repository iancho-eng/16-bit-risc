#ifndef _ROB_H
#define _ROB_H

#include "ns3/ptr.h"
#include "ns3/object.h"
#include "ns3/core-module.h"

namespace ns3{


    class ROB{
    private:
        int MAX_ENTRIES;
        int num_entries;
        int IPC;

        // void step();
        // void canAccept();
        // void allocate();
        // void retire();
        // void commit();

    public:
        ROB();
        
    };

}


#endif