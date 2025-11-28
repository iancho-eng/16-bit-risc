#ifndef _LSQ_H
#define _LSQ_H

#include "ns3/ptr.h"
#include "ns3/object.h"
#include "ns3/core-module.h"

namespace ns3
{

    class LSQ{
    private:
        int MAX_ENTRIES;
        int num_entries;

    public:
        LSQ();

        void step();
        // void canAccept();
        // void allocate();
        // void retire();
        // void ldFwd();
        // void commit();
    };

}



#endif