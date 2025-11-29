//#include "../header/ROB.h"

//#include "ns3/ptr.h"
//#include "ns3/object.h"
//#include "ns3/core-module.h"


    // // The only constructor
    // ROB::ROB() {
    //     // default
    //     MAX_ENTRIES = 1;
    //     num_entries = 1;
    //     IPC = 1;
        
    // }

#include <vector>
#include "MemTemplate.h"

namespace ns3 {

class Rob {
public:
  struct Entry {
    CpuFIFO::ReqMsg req;
    bool valid;
  };

  Rob(int maxEntries, int ipc)
    : m_maxEntries(maxEntries),
      m_ipc(ipc),
      m_head(0),
      m_tail(0),
      m_numEntries(0),
      m_entries(maxEntries)
  {}

  bool canAccept() const {
    return m_numEntries < m_maxEntries;
  }

  // Returns ROB index or -1 on failure
  int allocate(const CpuFIFO::ReqMsg &req) {
    if (!canAccept()) return -1;

    Entry &e = m_entries[m_tail];
    e.req   = req;
    e.valid = true;

    int allocatedIndex = m_tail;

    m_tail = (m_tail + 1) % m_maxEntries;
    m_numEntries++;

    // Compute instructions commit immediately (ready = 1)
    if (req.type == CpuFIFO::REQTYPE::COMPUTE) {
      commit(allocatedIndex);
    }

    return allocatedIndex;
  }

  void commit(int robIndex) {
    // Mark as ready (1 = true)
    m_entries[robIndex].req.ready = 1;
  }

  void step() {
    retire();
  }

  bool empty() const {
    return m_numEntries == 0;
  }

private:
  void retire() {
    int retired = 0;

    while (retired < m_ipc && m_numEntries > 0) {
      Entry &headEntry = m_entries[m_head];

      // Stop as soon as head isn’t ready or not valid
      if (!headEntry.valid || headEntry.req.ready == 0) {
        break;
      }

      // Retire 
      headEntry.valid = false;
      retired++;
      m_numEntries--;
      m_head = (m_head + 1) % m_maxEntries;
    }
  }

  int m_maxEntries;
  int m_ipc;
  int m_head;
  int m_tail;
  int m_numEntries;
  std::vector<Entry> m_entries;
};

} 

