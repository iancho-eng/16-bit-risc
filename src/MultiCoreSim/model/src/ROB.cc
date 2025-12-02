#include <vector>
#include <iostream>
#include "../header/ROB.h"

namespace ns3 {

  ROB::ROB(int maxEntries, int ipc)
  {
      MAX_ENTRIES = maxEntries;
      IPC = ipc;
      head = 0;
      tail = 0;
      num_entries = 0;
      m_entries.resize(maxEntries);
  }

  bool ROB::canAccept()
  {
    return num_entries < MAX_ENTRIES;
  }

  int ROB::allocate(const CpuFIFO::ReqMsg &req) {
    if (!canAccept()){
      return -1;
    } 

    Entry &e = m_entries[tail];
    e.req   = req;
    e.valid = true;

    int allocatedIndex = tail;

    tail = (tail + 1) % MAX_ENTRIES;
    num_entries++;

    if (req.type == CpuFIFO::REQTYPE::COMPUTE) {
      commit(allocatedIndex);
    }

    return allocatedIndex;
  }

  void ROB::commit(int robIndex) {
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

      if (!headEntry.valid || headEntry.req.ready == 0) {
        break;
      }

      headEntry.valid = false;
      retired++;
      num_entries--;
      head = (head + 1) % MAX_ENTRIES;
    }
    
    // for debugging
    static int retire_count = 0;
    if (retired > 0) {
      retire_count += retired;
      if (retire_count % 100 == 0) {
        std::cout << "ROB retired " << retire_count << " total instructions, current entries=" << num_entries << std::endl;
      }
    }
  }

} 
