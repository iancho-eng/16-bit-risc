#include <vector>
#include "MemTemplate.h"
#include "../header/LSQ.h"
#include "../header/ROB.h"

namespace ns3 {

  LSQ::Lsq(int maxEntries, ROB *ROB)
      m_maxEntries = maxEntries;
      m_head = 0;
      m_tail = 0;
      m_numEntries = 0;
      m_entries = maxEntries;
      m_rob = rob;
  {}

  bool LSQ::canAccept() const {
    return m_numEntries < m_maxEntries;
  }

  // Returns LSQ index or -1 on failure
  int LSQ::allocate(const CpuFIFO::ReqMsg &req, int robIndex) {
    if (!canAccept()){
      return -1;
    } 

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

  void LSQ::loadFwd(int loadIndex) {
    Entry &loadEntry = m_entries[loadIndex];
    if (!loadEntry.valid || !loadEntry.isLoad) {
      return;
    }
    uint64_t addr = loadEntry.req.addr;

    for (int i = 0; i < m_maxEntries; ++i) {
      Entry &e = m_entries[i];
      if (!e.valid || !e.isStore){
        continue;
      }
      if (e.req.addr != addr){
        continue;
      } 
      if (e.req.ready == 0){
        continue;
      } // store not committed

      // Forwarding hit
      loadEntry.needsMem = false;
      loadEntry.done     = true;
      m_rob->commit(loadEntry.robIndex);
      break;
    }
  }

  void LSQ::pushToCache(CpuFIFO *cpuFifo, uint64_t cpuCycle) {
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

  void LSQ::rxFromCache(CpuFIFO *cpuFifo) {
    // Pop all responses and match by msgId
    while (!cpuFifo->m_rxFIFO.IsEmpty()) {
      CpuFIFO::RespMsg resp = cpuFifo->m_rxFIFO.GetFrontElement();
      cpuFifo->m_rxFIFO.PopElement();

      // Find LSQ entry with same msgId
      for (int i = 0; i < m_maxEntries; ++i) {
        Entry &e = m_entries[i];
        if (!e.valid){
          continue;
        } 
        if (e.req.msgId != resp.msgId){
          continue;
        }

        if (e.isLoad) {
          m_rob->commit(e.robIndex);
        }

        e.done = true;
        break;
      }
    }
  }

  void LSQ::step(CpuFIFO *cpuFifo, uint64_t cpuCycle) {
    pushToCache(cpuFifo, cpuCycle);
    rxFromCache(cpuFifo);
  }

  bool LSQ::empty() {
    return m_numEntries == 0; 
  }
} 
