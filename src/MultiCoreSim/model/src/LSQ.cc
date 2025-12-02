#include <vector>
#include "../header/MemTemplate.h"
#include "../header/LSQ.h"
#include "../header/ROB.h"

namespace ns3 {

  LSQ::LSQ(int maxEntries, ROB *rob)
  {
      MAX_ENTRIES = maxEntries;
      head = 0;
      tail = 0;
      num_entries = 0;
      entries = maxEntries;
      m_ROB = rob;
      m_entries.resize(maxEntries);  // initialize vector with proper size
  }

  bool LSQ::canAccept()
  {
    return num_entries< MAX_ENTRIES;
  }

  // Returns LSQ index or -1 on failure
  int LSQ::allocate(const CpuFIFO::ReqMsg &req, int robIndex) {
    if (!canAccept()){
      return -1;
    } 

    Entry &e   = m_entries[tail];
    e.req      = req;
    e.robIndex = robIndex;
    e.isLoad   = (req.type == CpuFIFO::REQTYPE::READ);
    e.isStore  = (req.type == CpuFIFO::REQTYPE::WRITE);
    e.sentToCache = false;
    e.done        = false;
    e.valid       = true;
    e.needsMem    = e.isLoad; // loads need memory by default

    int allocatedIndex = tail;

    tail = (tail + 1) % MAX_ENTRIES;
    num_entries++;

    // Stores commit immediately (not waiting for data)
    // but still need to go to memory
    if (e.isStore) {
      m_ROB->commit(robIndex);
      e.needsMem = true;  // stores need to go to cache
    }

    return allocatedIndex;
  }

  void LSQ::loadFwd(int loadIndex) {
    Entry &loadEntry = m_entries[loadIndex];
    if (!loadEntry.valid || !loadEntry.isLoad) {
      return;
    }
    uint64_t addr = loadEntry.req.addr;

    for (int i = 0; i < MAX_ENTRIES; ++i) {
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
      m_ROB->commit(loadEntry.robIndex);
      break;
    }
  }

  void LSQ::pushToCache(CpuFIFO *cpuFifo, uint64_t cpuCycle) {
    // debugging
    static bool debug_once = true;
    if (debug_once && num_entries > 0) {
      std::cout << "LSQ pushToCache called at cycle " << cpuCycle << ", num_entries=" << num_entries << std::endl;
      debug_once = false;
    }
    
    for (int count = 0, idx = head; count < num_entries; ++count) {
      Entry &e = m_entries[idx];
      if (e.valid && e.needsMem && !e.sentToCache) {
        if (!cpuFifo->m_txFIFO.IsFull()) {
          CpuFIFO::ReqMsg msg = e.req;
          msg.fifoInserionCycle = cpuCycle;
          cpuFifo->m_txFIFO.InsertElement(msg);
          e.sentToCache = true;
          
          // debugging
          static int push_count = 0;
          push_count++;
          if (push_count <= 10) {
            std::cout << "LSQ pushed request " << msg.msgId << " to cache at cycle " << cpuCycle << std::endl;
          }
        } else {
          static int fifo_full_count = 0;
          if (fifo_full_count < 5) {
            std::cout << "CPU txFIFO is full at cycle " << cpuCycle << std::endl;
            fifo_full_count++;
          }
        }
        break;
      }
      idx = (idx + 1) % MAX_ENTRIES;
    }
  }

  void LSQ::rxFromCache(CpuFIFO *cpuFifo) {
    // Pop all responses and match by msgId
    while (!cpuFifo->m_rxFIFO.IsEmpty()) {
      CpuFIFO::RespMsg resp = cpuFifo->m_rxFIFO.GetFrontElement();
      cpuFifo->m_rxFIFO.PopElement();

      static int rx_count = 0;
      rx_count++;
      // debugging
      if (rx_count <= 10) {
        std::cout << "LSQ received response msgId=" << resp.msgId << std::endl;
      }

      // Find LSQ entry with same msgId
      for (int i = 0; i < MAX_ENTRIES; ++i) {
        Entry &e = m_entries[i];
        if (!e.valid){
          continue;
        } 
        if (e.req.msgId != resp.msgId){
          continue;
        }

        // commit loads when data comes back
        // stores already committed, just mark done
        if (e.isLoad) {
          m_ROB->commit(e.robIndex);
        }

        e.done = true;
        e.needsMem = false;
        break;
      }
    }
  }

  void LSQ::step(CpuFIFO *cpuFifo, uint64_t cpuCycle) {
    pushToCache(cpuFifo, cpuCycle);
    rxFromCache(cpuFifo);
    retire();
  }

  bool LSQ::empty() {
    return num_entries == 0; 
  }

  void LSQ::retire() {
    // remove entries that are done (from head of the queue)
    while (num_entries > 0) {
      Entry &headEntry = m_entries[head];
      
      // stores: remove when done (data written to cache)
      // loads: remove when done (data received or forwarded)
      if (!headEntry.valid || !headEntry.done) {
        break;  // stop at first entry that is not done
      }
      
      // remove the entry
      headEntry.valid = false;
      num_entries--;
      head = (head + 1) % MAX_ENTRIES;
    }
  }
} 
