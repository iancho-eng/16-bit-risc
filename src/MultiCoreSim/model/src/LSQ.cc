//#include "../header/LSQ.h"

//#include "ns3/ptr.h"
//#include "ns3/object.h"
//#include "ns3/core-module.h"

//namespace ns3{

  //  LSQ::LSQ()
    //{
     //   MAX_ENTRIES = 1;
       // num_entries = 10;
    //}

    //void LSQ::step()
    //{
      //  for(int i; i < num_entries; i++)
        //{
          //  printf("%d", num_entries);
        //}
   // }
//}


#include <vector>
#include "MemTemplate.h"
#include "../header/LSQ.h"
#include "../header/ROB.h"

namespace ns3 {

class Lsq {
public:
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

  Lsq(int maxEntries, ROB *rob)
    : m_maxEntries(maxEntries),
      m_head(0),
      m_tail(0),
      m_numEntries(0),
      m_entries(maxEntries),
      m_rob(rob)
  {}

  bool canAccept() const {
    return m_numEntries < m_maxEntries;
  }

  // Returns LSQ index or -1 on failure
  int allocate(const CpuFIFO::ReqMsg &req, int robIndex) {
    if (!canAccept()) return -1;

    Entry &e   = m_entries[m_tail];
    e.req      = req;
    e.robIndex = robIndex;
    e.isLoad   = (req.type == CpuFIFO::REQTYPE::READ);
    e.isStore  = (req.type == CpuFIFO::REQTYPE::WRITE);
    e.sentToCache = false;
    e.done        = false;
    e.valid       = true;
    e.needsMem    = e.isLoad; // loads need memory by default

    int allocatedIndex = m_tail;

    m_tail = (m_tail + 1) % m_maxEntries;
    m_numEntries++;

    // Stores commit immediately
    if (e.isStore) {
      m_rob->commit(robIndex);
      // You may or may not want to send the store to memory;
      // keep it simple first.
      e.done = true;  // simplest assumption: store done here
      e.needsMem = false;
    }

    return allocatedIndex;
  }

  void loadFwd(int loadIndex) {
    Entry &loadEntry = m_entries[loadIndex];
    if (!loadEntry.valid || !loadEntry.isLoad) return;

    uint64_t addr = loadEntry.req.addr;

    for (int i = 0; i < m_maxEntries; ++i) {
      Entry &e = m_entries[i];
      if (!e.valid || !e.isStore) continue;
      if (e.req.addr != addr) continue;
      if (e.req.ready == 0) continue; // store not committed

      // Forwarding hit
      loadEntry.needsMem = false;
      loadEntry.done     = true;
      m_rob->commit(loadEntry.robIndex);
      break;
    }
  }

  void pushToCache(CpuFIFO *cpuFifo, uint64_t cpuCycle) {
    for (int count = 0, idx = m_head; count < m_numEntries; ++count) {
      Entry &e = m_entries[idx];
      if (e.valid && e.needsMem && !e.sentToCache) {
        if (!cpuFifo->m_txFIFO.IsFull()) {
          CpuFIFO::ReqMsg msg = e.req;
          msg.fifoInserionCycle = cpuCycle;
          cpuFifo->m_txFIFO.InsertElement(msg);
          e.sentToCache = true;
        }
        break;
      }
      idx = (idx + 1) % m_maxEntries;
    }
  }

  void rxFromCache(CpuFIFO *cpuFifo) {
    // Pop all responses and match by msgId
    while (!cpuFifo->m_rxFIFO.IsEmpty()) {
      CpuFIFO::RespMsg resp = cpuFifo->m_rxFIFO.GetFrontElement();
      cpuFifo->m_rxFIFO.PopElement();

      // Find LSQ entry with same msgId
      for (int i = 0; i < m_maxEntries; ++i) {
        Entry &e = m_entries[i];
        if (!e.valid) continue;
        if (e.req.msgId != resp.msgId) continue;

        if (e.isLoad) {
          m_rob->commit(e.robIndex);
        }

        e.done = true;
        break;
      }
    }
  }

  void step(CpuFIFO *cpuFifo, uint64_t cpuCycle) {
    pushToCache(cpuFifo, cpuCycle);
    rxFromCache(cpuFifo);
  }

  bool empty() const {
    return m_numEntries == 0; 
  }

private:
  int m_maxEntries;
  int m_head;
  int m_tail;
  int m_numEntries;
  std::vector<Entry> m_entries;
  ROB *m_rob;
};

} 
