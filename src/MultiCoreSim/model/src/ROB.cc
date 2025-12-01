//#include "../header/ROB.h"

//#include "ns3/ptr.h"
//#include "ns3/object.h"
//#include "ns3/core-module.h"

#include <vector>
#include "../header/ROB.h"

namespace ns3 {

  ROB::ROB(int maxEntries, int ipc)
  {
      MAX_ENTRIES = maxEntries;
      IPC = ipc;
      head = 0;
      tail = 0;
      num_entries = 0;
  }

  bool ROB::canAccept()
  {
    return num_entries < MAX_ENTRIES;
  }

  // Returns ROB index or -1 on failure
  int ROB::allocate(const CpuFIFO::ReqMsg &req) {
    if (!canAccept()) return -1;

    Entry &e = m_entries[tail];
    e.req   = req;
    e.valid = true;

    int allocatedIndex = tail;

    tail = (tail + 1) % MAX_ENTRIES;
    num_entries++;

    // Compute instructions commit immediately (ready = 1)
    if (req.type == CpuFIFO::REQTYPE::COMPUTE) {
      commit(allocatedIndex);
    }

    return allocatedIndex;
  }

  void ROB::commit(int robIndex) {
    // Mark as ready (1 = true)
    m_entries[robIndex].req.ready = 1;
  }

  void ROB::step() {
    retire();
  }

  bool ROB::empty()
  {
    return num_entries == 0;
  }

  void ROB::retire() {
    int retired = 0;

    while (retired < IPC && num_entries > 0) {
      Entry &headEntry = m_entries[head];

      // Stop as soon as head isn’t ready or not valid
      if (!headEntry.valid || headEntry.req.ready == 0) {
        break;
      }

      // Retire 
      headEntry.valid = false;
      retired++;
      num_entries--;
      head = (head + 1) % MAX_ENTRIES;
    }
  }

} 

