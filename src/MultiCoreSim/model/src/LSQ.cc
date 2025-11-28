#include "../header/LSQ.h"

#include "ns3/ptr.h"
#include "ns3/object.h"
#include "ns3/core-module.h"

namespace ns3{

    LSQ::LSQ()
    {
        MAX_ENTRIES = 1;
        num_entries = 10;
    }

    void LSQ::step()
    {
        for(int i; i < num_entries; i++)
        {
            printf("%d", num_entries);
        }
    }
}
