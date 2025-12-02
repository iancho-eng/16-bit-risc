/*
 * File  :      MCoreSimProjectXml.h
 * Author:      Salah Hessien
 * Email :      salahga@mcmaster.ca
 *
 * Created On February 16, 2020
 */

#include "../header/CpuCoreGenerator.h"

namespace ns3 {

    // override ns3 type
    TypeId CpuCoreGenerator::GetTypeId(void) {
        static TypeId tid = TypeId("ns3::CpuCoreGenerator")
               .SetParent<Object > ();
        return tid;
    }

    // The only constructor
    CpuCoreGenerator::CpuCoreGenerator(CpuFIFO* associatedCpuFIFO): m_rob(32, 4), m_lsq(16, &m_rob) {
        // default
        m_coreId         = 1;
        m_cpuCycle       = 1;
        m_bmFileName     = "trace_C0.trc";
        m_dt             = 1;
        m_clkSkew        = 0;
        m_cpuMemReq      = CpuFIFO::ReqMsg();
        m_cpuMemResp     = CpuFIFO::RespMsg();
        m_cpuFIFO        = associatedCpuFIFO;
        m_cpuReqDone     = false;
        m_newSampleRdy   = false;
        m_cpuCoreSimDone = false;
        m_logFileGenEnable = false;
        m_prevReqFinish    = true;
        m_prevReqFinishCycle = 0;
        m_prevReqArriveCycle = 0;
        m_cpuReqCnt      = 0;
        m_cpuRespCnt     = 0;
        m_number_of_OoO_requests = 1;
        m_remainingComputes = 0;
        m_hasMemReqForLine = false;
    }

    // We don't do any dynamic allocations
    CpuCoreGenerator::~CpuCoreGenerator() {
    }

    // set Benchmark file name
    void CpuCoreGenerator::SetBmFileName (std::string bmFileName) {
        m_bmFileName = bmFileName;
    }

    void CpuCoreGenerator::SetCpuTraceFile (std::string fileName) {
        m_cpuTraceFileName = fileName; 
    }

    void CpuCoreGenerator::SetCtrlsTraceFile (std::string fileName) {
        m_CtrlsTraceFileName = fileName;
    }

    // set CoreId
    void CpuCoreGenerator::SetCoreId (int coreId) {
      m_coreId = coreId;
    }

    // get core id
    int CpuCoreGenerator::GetCoreId () {
      return m_coreId;
    }

    // set dt
    void CpuCoreGenerator::SetDt (double dt) {
      m_dt = dt;
    }

    // get dt
    int CpuCoreGenerator::GetDt () {
      return m_dt;
    }

    // set clk skew
    void CpuCoreGenerator::SetClkSkew (double clkSkew) {
       m_clkSkew = clkSkew;
    }

    // get simulation done flag
    bool CpuCoreGenerator::GetCpuSimDoneFlag() {
      return m_cpuCoreSimDone;
    }

    void CpuCoreGenerator::SetLogFileGenEnable (bool logFileGenEnable ) {
      m_logFileGenEnable = logFileGenEnable;
    }

    void CpuCoreGenerator::SetOutOfOrderStages(int stages)
    {
      m_number_of_OoO_requests = stages;
      //std::cout<<"stages="<<m_number_of_OoO_requests<<std::endl;
    }
    
    // The init function starts the generator calling once very m_dt NanoSeconds.
    void CpuCoreGenerator::init() {
        std::cout << "Core " << m_coreId << " init called, opening: " << m_bmFileName << std::endl;
        m_bmTrace.open(m_bmFileName.c_str());
        
        // debugging
        if (!m_bmTrace.is_open()) {
            std::cout << "ERROR: Failed to open trace file: " << m_bmFileName << std::endl;
        } else {
            std::cout << "Trace file opened successfully, LogGenEnable=" << m_logFileGenEnable << std::endl;
        }
        
        Simulator::Schedule(NanoSeconds(m_clkSkew), &CpuCoreGenerator::Step, Ptr<CpuCoreGenerator > (this));
    }

    // This function does most of the functionality.
    void CpuCoreGenerator::ProcessTxBuf() {
        std::string fline;
        // uint64_t newArrivalCycle;

        Logger::getLogger()->setClkCount(this->m_coreId, this->m_cpuCycle);
        
        if (m_cpuReqDone == false) {
            // First, allocate any remaining compute instructions from the current line
            while (m_remainingComputes > 0 && m_rob.canAccept()) {
                CpuFIFO::ReqMsg computeReq;
                computeReq.type = CpuFIFO::REQTYPE::COMPUTE;
                computeReq.addr = 0;  // Compute instructions have no address
                computeReq.msgId = IdGenerator::nextReqId();
                computeReq.reqCoreId = m_coreId;
                computeReq.ready = 0;
                computeReq.cycle = m_cpuCycle;
                
                int robIdx = m_rob.allocate(computeReq);
                if (robIdx >= 0) {
                    m_remainingComputes--;
                    m_cpuReqCnt++;
                    if (m_cpuCycle % 100 == 0 && m_remainingComputes > 0) {
                        std::cout << "  Allocated compute, remaining=" << m_remainingComputes << std::endl;
                    }
                } else {
                    break;  // ROB is full, try again next cycle
                }
            }
            
            // If we finished compute instructions, try to allocate the memory request
            if (m_remainingComputes == 0 && m_hasMemReqForLine) {
                // Check if both ROB and LSQ can accept
                if (m_rob.canAccept() && m_lsq.canAccept()) {
                    // First allocate in ROB
                    m_memReqForLine.ready = 0;
                    int robIdx = m_rob.allocate(m_memReqForLine);
                    
                    if (robIdx >= 0) {
                        // Then allocate in LSQ
                        int lsqIdx = m_lsq.allocate(m_memReqForLine, robIdx);
                        
                        if (lsqIdx >= 0) {
                            // Check for load forwarding
                            if (m_memReqForLine.type == CpuFIFO::REQTYPE::READ) {
                                m_lsq.loadFwd(lsqIdx);
                            }
                            
                            Logger::getLogger()->addRequest(this->m_coreId, m_memReqForLine);
                            m_cpuReqCnt++;
                            m_hasMemReqForLine = false;  // Done with this line
                            m_newSampleRdy = false;  // Ready to read next line
                            
                            if (m_logFileGenEnable) {
                                std::cout << "Cpu " << m_coreId << " MemReq: ReqId = " << m_memReqForLine.msgId 
                                          << ", CpuClkTic = " <<  m_cpuCycle << std::endl;
                                std::cout << "\t\tMemAddr = " << m_memReqForLine.addr 
                                          << ", ReqType (0:Read, 1:Write) = " << m_memReqForLine.type << std::endl;
                            }
                        }
                    }
                }
            }
            
            // Read next line if we're ready (finished with previous line)
            if (m_newSampleRdy == false && m_remainingComputes == 0 && !m_hasMemReqForLine) {
                if (getline(m_bmTrace, fline)) {
                    m_newSampleRdy = true;
                    
                    if (m_logFileGenEnable) {
                        std::cout << "Cycle " << m_cpuCycle << " Read trace line: " << fline << std::endl;
                    }
                    
                    // Parse new format: [compute_count] [address] [dummy] [R/W] [cycle]
                    size_t pos1 = fline.find(" ");
                    std::string computeStr = fline.substr(0, pos1);
                    
                    size_t pos2 = fline.find(" ", pos1 + 1);
                    std::string addrStr = fline.substr(pos1 + 1, pos2 - pos1 - 1);
                    
                    size_t pos3 = fline.find(" ", pos2 + 1);
                    std::string dummy = fline.substr(pos2 + 1, pos3 - pos2 - 1);
                    
                    size_t pos4 = fline.find(" ", pos3 + 1);
                    std::string type = fline.substr(pos3 + 1, pos4 - pos3 - 1);
                    
                    std::string cyc = fline.substr(pos4 + 1);
                    
                    // Parse compute count
                    m_remainingComputes = atoi(computeStr.c_str());
                    
                    // Parse memory request
                    m_memReqForLine.addr = (uint64_t) strtol(addrStr.c_str(), NULL, 16);
                    m_memReqForLine.cycle = (uint64_t) strtol(cyc.c_str(), NULL, 10);
                    m_memReqForLine.type = (type == "R") ? CpuFIFO::REQTYPE::READ : CpuFIFO::REQTYPE::WRITE;
                    m_memReqForLine.msgId = IdGenerator::nextReqId();
                    m_memReqForLine.reqCoreId = m_coreId;
                    m_memReqForLine.fifoInserionCycle = m_cpuCycle;
                    m_hasMemReqForLine = true;
                }
            }
        }

        // Check if we've reached end of file
        if (!m_cpuReqDone && (m_bmTrace.eof() || (m_bmTrace.fail() && !m_bmTrace.is_open()))) {
          if (m_bmTrace.is_open()) {
              m_bmTrace.close();
          }
          m_cpuReqDone = true;
          
          // debugging
          std::cout << "Reached end of trace file at cycle " << m_cpuCycle << std::endl;
        }           
    } // void CpuCoreGenerator::ProcessTxBuf()

        void CpuCoreGenerator::ProcessRxBuf() {
        // Note: rxFromCache in LSQ.step() already handles popping responses
        // and committing loads. We just need to track retired instructions.
        
        // Count retired instructions (both compute and memory instructions)
        // The ROB retire function already marks them as retired
        // Here we just need to check when simulation is done
 
        // Debug output every 100 cycles
        if (m_cpuCycle % 100 == 0) {
            std::cout << "Cycle " << m_cpuCycle << ": ReqDone=" << m_cpuReqDone 
                      << ", ROB empty=" << m_rob.empty() 
                      << ", LSQ empty=" << m_lsq.empty() 
                      << ", remaining computes=" << m_remainingComputes
                      << ", has mem req=" << m_hasMemReqForLine << std::endl;
        }
        
        // schedule next run or finish simulation if processing end
        // Simulation is done when:
        // 1. All trace lines have been read (m_cpuReqDone)
        // 2. Both ROB and LSQ are empty (all instructions retired)
        if (m_cpuReqDone == true && m_rob.empty() && m_lsq.empty()) {
          m_cpuCoreSimDone = true;
          Logger::getLogger()->traceEnd(this->m_coreId);
          std::cout << "Cpu " << m_coreId << " Simulation End @ processor cycle # " << m_cpuCycle << std::endl;
        }
        else {
          // Schedule the next run
          Simulator::Schedule(NanoSeconds(m_dt), &CpuCoreGenerator::Step, Ptr<CpuCoreGenerator > (this));
          m_cpuCycle++;
        }

    } // CpuCoreGenerator::ProcessRxBuf()

    /**
     * Runs one mobility Step for the given vehicle generator.
     * This function is called each interval dt
     */
    void CpuCoreGenerator::Step(Ptr<CpuCoreGenerator> cpuCoreGenerator) {
        // step ROB and LSQ first
        cpuCoreGenerator->m_rob.step();
        cpuCoreGenerator->m_lsq.step(cpuCoreGenerator->m_cpuFIFO, cpuCoreGenerator->m_cpuCycle);
        
        cpuCoreGenerator->ProcessTxBuf();
        cpuCoreGenerator->ProcessRxBuf();
    }
}
