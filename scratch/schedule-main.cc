#include <ns3/assert.h>
#include <ns3/rdma-client-helper.h>
#include <ns3/rdma-client.h>
#include <ns3/rdma-driver.h>
#include <ns3/rdma.h>
#include <ns3/sim-setting.h>
#include <ns3/switch-node.h>

#include "ns3/applications-module.h"
#include "ns3/broadcom-node.h"
#include "ns3/conga-routing.h"
#include "ns3/conweave-voq.h"
#include "ns3/core-module.h"
#include "ns3/error-model.h"
#include "ns3/global-route-manager.h"
#include "ns3/internet-module.h"
#include "ns3/ipv4-static-routing-helper.h"
#include "ns3/letflow-routing.h"
#include "ns3/packet.h"
#include "ns3/point-to-point-helper.h"
#include "ns3/qbb-helper.h"
#include "ns3/qbb-net-device.h"
#include "ns3/rdma-hw.h"
#include "ns3/settings.h"

// #include "ns3/UtilityFunction.h"
// #include "ns3/NetworkMonitor.h"1
// #include "ns3/WorkQueueElement.h"
// #include "ns3/NetworkPath.h"
#include "ns3/network-monitor.h"
#include "ns3/network-path.h"
#include "ns3/credit-entity.h"
#include "ns3/work-queue-element.h"
#include "ns3/utility-function.h"
#include "ns3/schedule-rdma.h"

#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>


using namespace ns3;
using namespace std;

NS_LOG_COMPONENT_DEFINE ("Schedule-Main");

struct Instance : public Object{
  uint32_t roundMax;
  vector<Ptr<WQE>> WQEList ;
  
  Instance() : roundMax(0), WQEList() {}

  // 打印函数
  void print() const {
    std::cout << "Instance: [RoundMax: " << roundMax 
              << ", WQEs:\n";
              
    for (const auto& wqe : WQEList) {
        std::cout << "  ";
        wqe->print();
    }
    std::cout << "]\n";
  }

};

  // 结果结构体，包含所有初始化后的数据
// struct Result {
//     std::vector<Ptr<WQE>> WQEs;
//     std::vector<Ptr<NetworkPath>> paths;
//     Ptr<NetworkMonitor> networkMonitor;
//     std::vector<Ptr<Instance>> instances;
// } result;

// // 初始化函数
// Result initData() {


//   // 1. 初始化5个WQE结构体
//   for (int i = 0; i < 5; i++) {
//     Ptr<WQE> wqe = CreateObject<WQE>();
//       wqe->id = i;
//       wqe->size = 512 * 1024;
//       wqe->arrivalTime = i * 100;
//       wqe->deadLine = i * 200 + 500;
//       wqe->weight = i + 500 ;
//       wqe->src = i;
//       wqe->dst = 10;
//       result.WQEs.push_back(wqe);
//   }

//     // 2. 初始化5个NetworkPath结构体
//     for (int i = 0; i < 11; i++) {
//       Ptr<NetworkPath> path = CreateObject<NetworkPath>();
//       path->id = i;
//       path->src = i ;
//       path->dst = 10;
//       path->velocity = 1024 *1024;
      
//       // 添加3-5个历史记录
//       for (int j = 0; j < 3 + (i % 3); j++) {
//           path->vHistory.push_back(j * 10 + i);
//       }
//       result.paths.push_back(path);
//     }


//   // 3. 初始化Network结构体
//   result.networkMonitor = CreateObject<NetworkMonitor>();
//   // 网络包含所有路径
//   for (const auto& path : result.paths) {
//     result.networkMonitor->pathList.push_back(path);
//   }
//   result.networkMonitor->pathNum = result.paths.size();
//   result.networkMonitor->convertToMap();


  
//   // // 4. 初始化5个Instance结构体
//   // for (int i = 0; i < 5; i++) {
//   //   Ptr<Instance> inst = CreateObject<Instance>();
//   //     inst->roundMax = 1000 + i * 200;
      
//   //     // 每个实例包含2-4个WQE
//   //     for (int j = 0; j < 2 + (i % 3); j++) {
//   //         uint32_t index = (i + j) % result.WQEs.size();
//   //         inst->WQEList.push_back(result.WQEs[index]);
//   //     }
//   //     result.instances.push_back(inst);
//   // }

//   return result;
// }

// ===================== 遍历输出函数 =====================

// 遍历WQE向量（索引方式）[6,8](@ref)
void printWQEs(const std::vector<Ptr<WQE>>& wqes) {
  std::cout << "\n===== Printing WQEs (Index) =====" << std::endl;
  for (size_t i = 0; i < wqes.size(); ++i) {
      std::cout << "WQE #" << i + 1 << ": ";
      wqes[i]->print();
  }
}

// 遍历NetworkPath向量（范围for循环）[6,7](@ref)
void printNetworkPaths(const std::vector<Ptr<NetworkPath>>& paths) {
  std::cout << "\n===== Printing NetworkPaths (Range-based for) =====" << std::endl;
  for (const auto& path : paths) {
      path->print();
  }
}

// 遍历Network向量（迭代器方式）[6,7](@ref)
void printNetworks(const std::vector<Ptr<NetworkMonitor>>& networks) {
  std::cout << "\n===== Printing Networks (Iterator) =====" << std::endl;
  for (auto it = networks.begin(); it != networks.end(); ++it) {
      (*it)->print();
  }
}

// 遍历Instance向量（Lambda表达式）[6,8](@ref)
void printInstances(const std::vector<Ptr<Instance>>& instances) {
  std::cout << "\n===== Printing Instances (Lambda) =====" << std::endl;
  std::for_each(instances.begin(), instances.end(), [](const Ptr<Instance> inst) {
      inst->print();
  });
}

/*------Load balancing parameters-----*/
// mode for load balancer, 0: flow ECMP, 2: DRILL, 3: Conga, 6: Letflow, 9: ConWeave
uint32_t lb_mode = 0;

// Conga params (based on paper recommendation)
Time conga_flowletTimeout = MicroSeconds(100);  // 100us
Time conga_dreTime = MicroSeconds(50);
Time conga_agingTime = MicroSeconds(500);
uint32_t conga_quantizeBit = 3;
double conga_alpha = 0.2;

// Letflow params
Time letflow_flowletTimeout = MicroSeconds(100);  // 100us
Time letflow_agingTime = MilliSeconds(2);  // just to clear the unused map entries for simul speed

// Conweave params
Time conweave_extraReplyDeadline = MicroSeconds(4);       // additional term to reply deadline
Time conweave_pathPauseTime = MicroSeconds(8);            // time to send packets to congested path
Time conweave_txExpiryTime = MicroSeconds(1000);          // waiting time for CLEAR
Time conweave_extraVOQFlushTime = MicroSeconds(32);       // extra for uncertainty
Time conweave_defaultVOQWaitingTime = MicroSeconds(500);  // default flush timer if no history
bool conweave_pathAwareRerouting = true;

/*------------------------ simulation variables -----------------------------*/
uint64_t one_hop_delay = 1000;  // nanoseconds
uint32_t cc_mode = 1;           // mode for congestion control, 1: DCQCN, 2: PCN, 3: HPCC, 7:Timely
uint32_t schedule_mode = 0;     // mode for schedule policy, 0: delayScheduling, 1: ECMP 2.RoundRobin 3.Non_delayScheduling 4.DirectSchedule
bool enable_qcn = true, enable_pfc = true, use_dynamic_pfc_threshold = true;
uint32_t packet_payload_size = 1000, l2_chunk_size = 0, l2_ack_interval = 0;
double pause_time = 5;  // PFC pause, microseconds
double flowgen_start_time = 2.0, flowgen_stop_time = 2.5, simulator_extra_time = 0.1;
double w_min = 0.0078125, w_max = 0.5;
// queue length monitoring time is not used in this simulator
// uint32_t qlen_dump_interval = 100000000, qlen_mon_interval = 1000;  // ns
uint64_t qlen_mon_start;               // ns
uint64_t qlen_mon_end;                 // ns
uint32_t switch_mon_interval = 10000;  // ns
uint64_t cnp_mon_start;                // ns
uint64_t cnp_monitor_bucket = 100000;  // ns
uint64_t irn_mon_start;                // ns
uint64_t irn_monitor_bucket = 100000;  // ns

FILE *pfc_file = NULL;
FILE *fct_output = NULL;
FILE *flow_input_stream = NULL;
FILE *cnp_output = NULL;
FILE *est_error_output = NULL;
FILE *voq_output = NULL;
FILE *voq_detail_output = NULL;
FILE *uplink_output = NULL;
FILE *conn_output = NULL;
FILE *wqe_output = NULL;
FILE *schedule_output = NULL;
FILE *queueLen_output = NULL;

std::string data_rate, link_delay, topology_file, flow_file;
std::string flow_input_file = "flow.txt";
std::string fct_output_file = "fct.txt";
std::string pfc_output_file = "pfc.txt";
std::string cnp_output_file = "cnp.txt";
std::string qlen_mon_file = "qlen.txt";
std::string voq_mon_file = "voq.txt";
std::string voq_mon_detail_file = "voq_detail.txt";
std::string uplink_mon_file = "uplink.txt";
std::string conn_mon_file = "conn.txt";
std::string est_error_output_file = "est_error.txt";
std::string wqe_output_file = "wqe_output.txt";
std::string schedule_output_file = "schedule_output.txt";
std::string queueLen_output_file = "queueLen_output.txt";

// CC params
double alpha_resume_interval = 55, rp_timer = 300, ewma_gain = 1 / 16;
double rate_decrease_interval = 4;
uint32_t fast_recovery_times = 1;
std::string rate_ai, rate_hai, min_rate = "100Mb/s";
std::string dctcp_rate_ai = "1000Mb/s";

uint32_t cnp_interval = 50;

bool clamp_target_rate = false, l2_back_to_zero = false;
double error_rate_per_link = 0.0;
uint32_t has_win = 1;
uint32_t global_t = 1;
uint32_t mi_thresh = 5;
bool var_win = false, fast_react = true;
bool multi_rate = true;
bool sample_feedback = false;
double u_target = 0.95;
uint32_t int_multi = 1;
bool rate_bound = true;
unordered_map<uint64_t, uint32_t> rate2kmax, rate2kmin;
unordered_map<uint64_t, double> rate2pmax;
unordered_map<uint32_t, Ptr<SwitchNode>> idxNodeToR;  // Id -> Ptr

// config of link-down scenario, ACK priority, and buffer
uint64_t link_down_time = 0;
uint32_t link_down_A = 0, link_down_B = 0;
uint32_t buffer_size = 0;  // 0 to set buffer size automatically

// Added from Here
double load = 10.0;
int enable_irn = 0;
int random_seed = 1;  // change this randomly if you want random expt

uint64_t maxRtt, maxBdp;

// app parameters
struct Interface {
  uint32_t idx;
  bool up;
  uint64_t delay;
  uint64_t bw;

  Interface() : idx(0), up(false) {}
};
map<Ptr<Node>, map<Ptr<Node>, Interface>> nbr2if;
// Mapping destination to next hop for each node: <node, <dest, <nexthop0, ...> > >
map<Ptr<Node>, map<Ptr<Node>, vector<Ptr<Node>>>> nextHop;
map<Ptr<Node>, map<Ptr<Node>, uint64_t>> pairDelay;
map<Ptr<Node>, map<Ptr<Node>, uint64_t>> pairTxDelay;
map<Ptr<Node>, map<Ptr<Node>, uint64_t>> pairBw;
map<Ptr<Node>, map<Ptr<Node>, uint64_t>> pairBdp;
map<Ptr<Node>, map<Ptr<Node>, uint64_t>> pairRtt;

// for uplink/Downlink monitoring at TOR switches (load balance performance)
std::map<uint32_t, std::vector<uint32_t>> torId2UplinkIf;
std::map<uint32_t, std::vector<uint32_t>> torId2DownlinkIf;

// input files
std::ifstream topof, flowf;
NodeContainer n;                         // node container
std::vector<Ipv4Address> serverAddress;  // server address

// flow generator
std::unordered_map<uint32_t, uint32_t> flows_per_host;
uint32_t flow_id = 0;
std::unordered_map<uint32_t, uint16_t> portNumber;
std::unordered_map<uint32_t, uint16_t> dportNumber;
uint16_t *port_per_host;

// Scheduling input flows from flow.txt
struct FlowInput {
    uint32_t src, dst, pg, maxPacketCount, port;
    double start_time;
    double deadline;
    uint32_t idx;
    uint32_t weight;
};
FlowInput flow_input = {0};  // global variable
uint32_t flow_num;
// uint32_t flow_index = -1;

std::vector<Ptr<WQE>> wqeList;
std::unordered_map<uint32_t, std::vector<Ptr<WQE>>> wqeMap; //src --  WQEList
std::unordered_map<uint32_t, Ptr<WQE>> wqeIdMap; //wqeId --  WQEList
std::unordered_map<uint32_t, Ptr<Node>> nodeMap; //wqeId --  WQEList
std::map<uint32_t,uint32_t> pathHopMap;
std::set<Ptr<SwitchNode>> torSwitchNodes; // TOR SWITCH 集合
std::unordered_map<std::string, std::string> pathRouteMap; //pathId --  route
/**
 * Read flow input from file "flowf"
 */
void ReadFlowInput() {
    if (flow_input.idx < flow_num) {
        flowf >> flow_input.src >> flow_input.dst >> flow_input.pg >> flow_input.maxPacketCount >>
            flow_input.start_time>> flow_input.deadline >> flow_input.weight;
        assert(n.Get(flow_input.src)->GetNodeType() == 0 &&
               n.Get(flow_input.dst)->GetNodeType() == 0);
    } else {
        std::cout << "*** input flow is over the prefixed number -- flow number : " << flow_num
                  << std::endl;
        std::cout << "*** flow_input.idx : " << flow_input.idx << std::endl;
        std::cout << "*** THIS IS THE LAST FLOW TO SEND :) " << std::endl;
    }
}


/**v 
 * Scheduling flows given in /config/L_XX....txt file
 */
void ScheduleFlowInputs() {
    NS_LOG_DEBUG("ScheduleFlowInputs at " << Simulator::Now());
    while (flow_input.idx < flow_num) {
        ReadFlowInput();
        uint32_t pg, src, dst, sport, dport, maxPacketCount, target_len;
        pg = flow_input.pg;
        src = flow_input.src;
        dst = flow_input.dst;
        
        // src port
        sport = portNumber[src];  // get a new port number
        // portNumber[src] = portNumber[src] + 1;

        // dst port
        dport = dportNumber[dst];
        // dportNumber[dst] = dportNumber[dst] + 1;

        target_len = flow_input.maxPacketCount;  // this is actually not packet-count, but bytes

        if (target_len == 0) {
            target_len = 1;
        }
        assert(n.Get(src)->GetNodeType() == 0 && n.Get(dst)->GetNodeType() == 0);

        Ptr<WQE> wqe = CreateObject<WQE>();
        wqe->arrivalTime = flow_input.start_time* (uint64_t)1000000000;
        wqe->lastScheduleTime = wqe->arrivalTime;
        wqe->deadLine = flow_input.deadline* (uint64_t)1000000000;
        wqe->src = flow_input.src;
        wqe->dst = flow_input.dst;
        wqe->id = flow_input.idx;
        wqe->size = flow_input.maxPacketCount;
        wqe->pg = flow_input.pg;
        wqe->sport = sport;
        wqe->dport = dport;
        wqe->weight = flow_input.weight * 5;
        wqeList.push_back(wqe);
        if(wqeMap.find(src) == wqeMap.end()){
            std::vector<Ptr<WQE>> wqeVector;
            wqeVector.push_back(wqe);
            wqeMap[src] = wqeVector;
        }else{
            std::vector<Ptr<WQE>>& wqeVector = wqeMap[src];
            wqeVector.push_back(wqe);
        }
        wqeIdMap[wqe->id] = wqe;
        flow_input.idx++;
    }
}

// /**
//  * Read flow input from file "flowf"
//  */
// void ReadFlowInput(std::vector<Ptr<WQE>> finishedWQEList) {
//   if (flow_index < flow_num) {s
//       Ptr<WQE> wqe = finishedWQEList[flow_index];
//       flow_input.idx = wqe->id;
//       flow_input.dst = wqe->dst;
//       flow_input.src = wqe->src;
//       flow_input.maxPacketCount = wqe->size;
//       flow_input.start_time = wqe->startTime;
//       assert(n.Get(flow_input.src)->GetNodeType() == 0 &&
//              n.Get(flow_input.dst)->GetNodeType() == 0);
//       flow_index++;
//   } else {
//       std::cout << "*** input flow is over the prefixed number -- flow number : " << flow_num
//                 << std::endl;
//       std::cout << "*** flow_input.idx : " << flow_input.idx << std::endl;
//       std::cout << "*** THIS IS THE LAST FLOW TO SEND :) " << std::endl;
//   }
// }

/**
 * Scheduling flows given in /config/L_XX....txt file
 */
// void ScheduleFlowInputs(std::vector<Ptr<WQE>> finishedWQEList) {
//   NS_LOG_DEBUG("ScheduleFlowInputs at " << Simulator::Now());
//   flow_num = finishedWQEList.size();
//   while (flow_index < flow_num && Seconds(flow_input.start_time) == Simulator::Now()) {
//       uint32_t pg, src, dst, sport, dport, maxPacketCount, target_len;
//       pg = flow_input.pg;
//       src = flow_input.src;
//       dst = flow_input.dst;

//       // src port
//       sport = portNumber[src];  // get a new port number
//       portNumber[src] = portNumber[src] + 1;

//       // dst port
//       dport = dportNumber[dst];
//       dportNumber[dst] = dportNumber[dst] + 1;

//       target_len = flow_input.maxPacketCount;  // this is actually not packet-count, but bytes
//       if (target_len == 0) {
//           target_len = 1;
//       }
//       assert(n.Get(src)->GetNodeType() == 0 && n.Get(dst)->GetNodeType() == 0);

//       /**
//        * Turn on if you want to record all input streams into output file for logging.
//        * But, the input stream can be found in config. We do not recommend to do this
//        * as it consumes storage resource, redundantly.
//        */
//       if (0) {  // logging input streams to "XXXX_out_in.txt"
//           /************************
//            * record flow's 4-tuple
//            ************************/
//           // fprintf(infile, "%u %u %u %u %u %lu\n", src, dst, sport, dport, target_len,
//           //         (uint64_t)(flow_input.start_time * (uint64_t)1000000000));
//           // fflush(infile);

//           /***********    FCT Tracking    **************/
//           UdpServerHelper server0(dport);
//           server0.SetAttribute("FlowSize", UintegerValue(target_len));
//           server0.SetAttribute("irn", BooleanValue(0));
//           server0.SetAttribute("StatHostSrc", UintegerValue(src));
//           server0.SetAttribute("StatHostDst", UintegerValue(dst));
//           server0.SetAttribute("StatRxLen", UintegerValue(target_len));
//           server0.SetAttribute("StatFlowID", UintegerValue(flow_input.idx));
//           server0.SetAttribute("Port", UintegerValue(dport));

//           ApplicationContainer apps0s = server0.Install(n.Get(dst));  // DST
//           apps0s.Start(Seconds(Time(0)));
//           apps0s.Stop(Seconds(100.0));
//       }  // end of logging input streams

//       if (pairRtt.find(n.Get(src)) == pairRtt.end() ||
//           pairRtt[n.Get(src)].find(n.Get(dst)) == pairRtt[n.Get(src)].end()) {
//           std::cerr << "pairRtt src: " << src << " -> dst: " << dst
//                     << " ==> cannot be found from database" << std::endl;
//           assert(false);
//       }

//       RdmaClientHelper clientHelper(
//           pg, serverAddress[src], serverAddress[dst], sport, dport, target_len,
//           0,maxRtt);
//       clientHelper.SetAttribute("StatFlowID", IntegerValue(flow_input.idx));

//       ApplicationContainer appCon = clientHelper.Install(n.Get(src));  // SRC
//       appCon.Start(Seconds(Time(0)));
//       appCon.Stop(Seconds(100.0));

//       ReadFlowInput(finishedWQEList);
//   }

//   // schedule the next time to run this function
//   if (flow_index < flow_num) {
//       Simulator::Schedule(Seconds(flow_input.start_time) - Simulator::Now(), &ScheduleFlowInputs,
//                           finishedWQEList);
//   }

// }

/**
 * @brief PFC event logging
 */
void get_pfc(FILE *fout, Ptr<QbbNetDevice> dev, uint32_t type) {
    uint32_t nodeId = dev->GetNode()->GetId();
    Ptr<Node> node = nodeMap[nodeId];
    if(node->GetNodeType() == 0){
        Ptr<ScheduleRDMA> scheduleRDMA = node->GetObject<ScheduleRDMA>();
        
    }
  // time, nodeID, nodeType, Interface's Idx, 0:resume, 1:pause
  fprintf(fout, "%lu %u %u %u %u\n", Simulator::Now().GetTimeStep(), dev->GetNode()->GetId(),
          dev->GetNode()->GetNodeType(), dev->GetIfIndex(), type);
}

uint64_t get_nic_rate(NodeContainer &n) {
  uint64_t avg_nic_rate;
  uint64_t n_servers = 0;
  for (uint32_t i = 0; i < n.GetN(); i++) {
      if (n.Get(i)->GetNodeType() == 0) {
          avg_nic_rate +=
              DynamicCast<QbbNetDevice>(n.Get(i)->GetDevice(1))->GetDataRate().GetBitRate();
          n_servers += 1;
      }
  }
  return avg_nic_rate / n_servers;
}

/**
 * @brief CNP frequency monitoring (timestamp nodeId ECN OoO Total)
 */  
void cnp_freq_monitoring(FILE *fout, Ptr<RdmaHw> rdmahw) {
  if (rdmahw->cnp_total > 0) {
      // flush
      fprintf(fout, "%lu %u %u %u %u\n", Simulator::Now().GetNanoSeconds(),
              rdmahw->m_node->GetId(), rdmahw->cnp_by_ecn, rdmahw->cnp_by_ooo, rdmahw->cnp_total);
      fflush(fout);

      // initialize
      rdmahw->cnp_by_ecn = 0;
      rdmahw->cnp_by_ooo = 0;
      rdmahw->cnp_total = 0;
  }

  // recursive callback
  Simulator::Schedule(NanoSeconds(cnp_monitor_bucket), &cnp_freq_monitoring, fout, rdmahw);
}

/**
 * @brief When one RDMA is finished, so does (1) QP, (2) RxQP, (3) write it on file fct.txt.
 */
void qp_finish(FILE *fout, Ptr<RdmaQueuePair> q) {
  uint32_t sid = Settings::ip_to_node_id(q->sip), did = Settings::ip_to_node_id(q->dip);
  uint64_t base_rtt = pairRtt[n.Get(sid)][n.Get(did)];
  uint64_t b = pairBw[n.Get(sid)][n.Get(did)];
  uint32_t total_bytes =
      q->m_size + ((q->m_size - 1) / packet_payload_size + 1) *
                      (CustomHeader::GetStaticWholeHeaderSize() -
                       IntHeader::GetStaticSize());  // translate to the minimum bytes required
                                                     // (with header but no INT)
  uint64_t standalone_fct = base_rtt + total_bytes * 8000000000lu / b;

  // XXX: remove rxQP from the receiver
  Ptr<Node> dstNode = n.Get(did);
  Ptr<RdmaDriver> rdma = dstNode->GetObject<RdmaDriver>();
  rdma->m_rdma->DeleteRxQp(q->sip.Get(), q->sport, q->dport, q->m_pg);
//   if(q->nextQPNum == 0){
//     rdma->m_rdma->DeleteRxQp(q->sip.Get(), q->sport, q->dport, q->m_pg);
//   }
    Ptr<Node> srcNode = n.Get(sid);
    // Ptr<RdmaDriver> srcRdma = srcNode->GetObject<RdmaDriver>();
    // srcRdma->m_rdma->Switch2NextQP(q);
    // 更新WQE的状态
    uint32_t wqeId = q->m_flow_id;
    Ptr<WQE> wqe = wqeIdMap[wqeId];
    wqe->realFullCompletionTime = Simulator::Now().GetTimeStep();
    Ptr<ScheduleRDMA> scheduleRDMA = srcNode->GetObject<ScheduleRDMA>();
    uint32_t dstIp = Settings::hostId2IpMap[wqe->dst];
    uint32_t dstTorId = Settings::hostIp2SwitchId[dstIp];
    std::string idleKey = wqe->targetPath->getIdleKey(wqe->src,dstTorId,wqe->targetPath->id);
    if(schedule_mode == 5){
        Ptr<CreditEntity> crediteEntity = wqe->targetPath->getCreditData(idleKey);
        crediteEntity->credit_SmartPollCQ();
    }else{
        wqe->targetPath->decreaseLoad(idleKey);
    }
    scheduleRDMA->updateIdleTime(wqe);
    wqe->state = 5;
    // scheduleRDMA->C++;
    scheduleRDMA->CIncrement(1);
    cout<<Simulator::Now()<<" WQE "<<wqe->id <<" finished\n";
    // double obj = scheduleRDMA->uf->compute(wqe->weight,wqe->deadLine,wqe->realSemiCompletionTime);
    // double obj = scheduleRDMA->uf->compute(wqe->size,wqe->realSemiCompletionTime - wqe->lastScheduleTime);
    double obj = scheduleRDMA->uf->compute(wqe->size,wqe->realSemiCompletionTime - wqe->arrivalTime);

  // fprintf(fout, "%lu QP complete\n", Simulator::Now().GetTimeStep());
  fprintf(fout, "%u %u %u %u %lu %lu %lu %lu\n", Settings::ip_to_node_id(q->sip),
          Settings::ip_to_node_id(q->dip), q->sport, q->dport, q->m_size,
        //   q->startTime.GetTimeStep(), (Simulator::Now() - q->startTime).GetTimeStep(),
        uint64_t(wqe->arrivalTime), (Simulator::Now()).GetTimeStep()-uint64_t(wqe->arrivalTime),
          standalone_fct);

        double carryTime = double(wqe->completionTime - wqe->startTime);
        double realCarryTime = double(wqe->realSemiCompletionTime - wqe->realStartTime);
        double accuracy =  abs(realCarryTime-carryTime)/realCarryTime;
    //   /home/seu/repos/ns-3/ns-allinone-3.19/ns-3.19/mix/output/123/123_out_est_error.txt
    fprintf(wqe_output, "%u %u %u %u %u %u %u %u %u %u %u %u %f %f\n", wqe->id,wqe->size, 
        wqe->src,wqe->dst,wqe->arrivalTime,wqe->deadLine,
        wqe->weight,wqe->startTime,wqe->completionTime,wqe->realStartTime,
        wqe->realSemiCompletionTime,wqe->realFullCompletionTime, obj, accuracy);

  // for debugging
  NS_LOG_DEBUG("%u %u %u %u %lu %lu %lu %lu\n" %
               (Settings::ip_to_node_id(q->sip), Settings::ip_to_node_id(q->dip), q->sport,
                q->dport, q->m_size, q->startTime.GetTimeStep(),
                (Simulator::Now() - q->startTime).GetTimeStep(), standalone_fct));
  Settings::cnt_finished_flows++;
  fflush(fout);
}

void qp_startTransmit(Ptr<RdmaQueuePair> q) {
    uint32_t flow_id = q->m_flow_id;
    Ptr<WQE> wqe = wqeIdMap[flow_id];
    wqe->realStartTime = Simulator::Now().GetTimeStep();
    // cout<<"WQE "<<wqe->id<<" realStartTime updation : "<< wqe->realStartTime<<"\n";
}

void qp_semiComplete(uint32_t flow_id) {
    Ptr<WQE> wqe = wqeIdMap[flow_id];
    // assert(wqe->state !=5);
    wqe->realSemiCompletionTime = Simulator::Now().GetTimeStep();
    // cout<<"WQE "<<wqe->id<<" realSemiCompletionTime updation : "<< wqe->realSemiCompletionTime<<"\n";
}

/**
 * @brief Calculate edge-to-edge delays, TX delays, and bandwidths
 */
void CalculateRoute(Ptr<Node> host) {
    // queue for the BFS.
    vector<Ptr<Node>> q;
    // Distance from the host to each node.
    map<Ptr<Node>, int> dis;
    map<Ptr<Node>, uint64_t> delay;
    map<Ptr<Node>, uint64_t> txDelay;
    map<Ptr<Node>, uint64_t> bw;
    // init BFS.
    q.push_back(host);
    dis[host] = 0;
    delay[host] = 0;
    txDelay[host] = 0;
    bw[host] = 0xfffffffffffffffflu;

    // BFS.
    for (int i = 0; i < (int)q.size(); i++) {
        Ptr<Node> now = q[i];
        int d = dis[now];
        for (auto it = nbr2if[now].begin(); it != nbr2if[now].end(); it++) {
            // skip down link
            if (!it->second.up) continue;
            Ptr<Node> next = it->first;
            // If 'next' have not been visited.
            if (dis.find(next) == dis.end()) {
                dis[next] = d + 1;
                delay[next] = delay[now] + it->second.delay;  // maybe nanoseconds?
                txDelay[next] = txDelay[now] + packet_payload_size * 1000000000lu * 8 /
                                                    it->second.bw;  // maybe nanoseconds?
                bw[next] = std::min(bw[now], it->second.bw);
                // we only enqueue switch, because we do not want packets to go through host as
                // middle point
                if (next->GetNodeType() == 1) {
                    q.push_back(next);
                }
            }
            // if 'now' is on the shortest path from 'next' to 'host'.
            if (d + 1 == dis[next]) {
                nextHop[next][host].push_back(now);
            }
        }
    }
    for (auto it : delay) {
        pairDelay[it.first][host] = it.second;
    }
    for (auto it : txDelay) {
        pairTxDelay[it.first][host] = it.second;
    }
    for (auto it : bw) {
        pairBw[it.first][host] = it.second;
    }
}
  

void CalculateRoutes(NodeContainer &n) {
  for (int i = 0; i < (int)n.GetN(); i++) {
      Ptr<Node> node = n.Get(i);
      if (node->GetNodeType() == 0) {
          CalculateRoute(node);
      }
  }
}

std::string getPahtRouteKey (uint32_t srcTorId, uint32_t dstTorId, uint32_t pathId){
    return std::to_string(srcTorId)+","+std::to_string(dstTorId)+","+std::to_string(pathId);
}

void WQEStartSimulation(Ptr<WQE> wqe){
    assert(Simulator::Now().GetTimeStep() == wqe->startTime);
    uint32_t srcAddress = serverAddress[wqe->src].Get();
    uint32_t srcTorId = Settings::hostIp2SwitchId[srcAddress];
    uint32_t dstAddress = serverAddress[wqe->dst].Get();
    uint32_t dstTorId = Settings::hostIp2SwitchId[dstAddress];
    std::string pathRouteKey = getPahtRouteKey(srcTorId,dstTorId,wqe->targetPath->id);
    std::cout<<Simulator::Now().GetTimeStep()<<" : "<< wqe->id<<" ( "<<wqe->size<<" )"<<" : "<<wqe->src <<" -> "<< pathRouteMap[pathRouteKey] <<" -> "<< wqe->dst <<" start scheduling\n";
    // ((uint8_t *)&path)[hopCount]
    std::string str = pathRouteMap[pathRouteKey];
    const char* p = str.data();
    time_t timep;

    time(&timep); //获取从1970至今过了多少秒，存入time_t类型的timep
    // printf("%s", ctime(&timep));//用ctime将秒数转化成字符串格式，输出：Thu Feb 28 14:14:17 2019
    fprintf(schedule_output, "%s,%lu,%u,(%u:%u->%s->%u),%u\n",ctime(&timep), Simulator::Now().GetTimeStep(),wqe->id,wqe->targetPath->id, wqe->src,p,wqe->dst,wqe->size);
    // fprintf(schedule_output, p);
    // fprintf(schedule_output, "->%u),%u,%u\n", wqe->dst,wqe->size ,wqe->targetPath->id);
    
    uint32_t src = wqe->src;
    uint32_t dst = wqe->dst;
    uint32_t pg = wqe->pg;
    uint32_t pathId = wqe->targetPath->id;
    // uint32_t pg = wqe->targetPath->id;
    uint32_t target_len = wqe->size;
    wqe->sport += pathId; //pathId和sport融合
    uint32_t sport =  wqe->sport;
    uint32_t dport = wqe->dport;
    RdmaClientHelper clientHelper(
        pg, serverAddress[src], serverAddress[dst], sport, dport, target_len,
        has_win ? (global_t == 1 ? maxBdp : pairBdp[n.Get(src)][n.Get(dst)]) : 0,
        global_t == 1 ? maxRtt : pairRtt[n.Get(src)][n.Get(dst)]);
    clientHelper.SetAttribute("StatFlowID", IntegerValue(wqe->id));
    clientHelper.SetAttribute("PathID", IntegerValue(pathId));
    ApplicationContainer appCon = clientHelper.Install(n.Get(src));  // SRC 
    appCon.Start(Seconds(Time(0)));
    appCon.Stop(Seconds(100.0));
}

void ScheduleSimulator(Ptr<ScheduleRDMA> scheduleRDMA) {
    //更新路径信息
    Ptr<NetworkMonitor> networkMonitor = scheduleRDMA->network;
    // if(networkMonitor->updateTime != Simulator::Now().GetTimeStep()){
    //     for(auto srcTor : torSwitchNodes){
    //         for(auto dstTor : torSwitchNodes){
    //             if(srcTor==dstTor){
    //                 continue;
    //             }
    //             std::map<uint32_t, std::set<uint32_t> > RoutingTable = srcTor->m_mmu->m_ecmpRouting.m_ecmpRoutingTable;
    //             std::set<uint32_t> pathIds= RoutingTable[dstTor->GetId()];
    //             std::string pathKey = networkMonitor->getPathKey(srcTor->GetId(),dstTor->GetId());
    //             for(auto pathId : pathIds)//起始地到目的地的路径列表
    //             {
    //                 std::vector<double> bwVec;
    //                 Ptr<SwitchNode> curNode = srcTor;
    //                 uint32_t pktType = 1;//数据报
    //                 for(uint32_t k = 0 ;k<5;k++){
    //                     double realBWPkt = curNode->GetPktRate(pktType);
    //                     if(realBWPkt>0 ){
    //                         bwVec.push_back(realBWPkt);
    //                     }
    //                     //获取每个路径的实时速率
    //                     uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
    //                     Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
    //                     Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
                       
    //                     bwVec.push_back(dev->GetDataRate().GetBitRate()/ 1000000000);//每条链路的带宽 bit / ns
                        
    //                     Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
    //                     if(devChannel == dev ){
    //                         devChannel =   channel->GetDevice(1);
    //                     }
    //                     Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
    //                     // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
    //                     curNode = nextNode;
    //                     if(nextNode->GetId() == dstTor->GetId()){
    //                         //获取目的地和其Tor之间的带宽
    //                         // double dstTorRate = DynamicCast<QbbNetDevice>(nextNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000;
    //                         // bwVec.push_back(dstTorRate);
    //                         double realBWPkt = nextNode->GetPktRate(pktType);
    //                         if(realBWPkt>0 ){
    //                             bwVec.push_back(realBWPkt);
    //                         }
    //                         break;
    //                     }
    //                 }
    //                 //计算该条路径的等效带宽
    //                 double finalBW = bwVec[std::min_element(bwVec.begin(),bwVec.end()) - bwVec.begin()];
    
    //                 Ptr<NetworkPath> networkPath = (networkMonitor->pathMap[pathKey])[pathId];
    //                 // networkPath->id = pathId;
    //                 // networkPath->src = i;
    //                 // networkPath->dst = j;
    //                 networkPath->velocity = finalBW;
    //                 networkPath->velocityList = bwVec;
    //                 // pathList.push_back(networkPath);
    //             }
    //         }
    //     }
    // }


    // for (uint32_t i = 0; i < n.GetN(); i++){
    //     Ptr<Node> srcServerNode = n.Get(i);
    //     if(srcServerNode->GetNodeType()==1){
    //         continue;
    //     }
    //     for(uint32_t j = 0; j < n.GetN(); j++){
    //         if(i==j){
    //             continue;
    //         }
    //         Ptr<Node> dstServerNode = n.Get(j);
    //         if(dstServerNode->GetNodeType()==1){
    //             continue;
    //         }
    //         std::string pathKey = networkMonitor->getPathKey(i,j);
    //         if(pathKey.empty()){
    //             continue;//链接在同一个交换机上，无需更新
    //         }
    //         assert(networkMonitor->pathMap.find(pathKey)!= networkMonitor->pathMap.end());
    //         uint32_t srcAddress = serverAddress[srcServerNode->GetId()].Get();
    //         uint32_t srcTorId = Settings::hostIp2SwitchId[srcAddress];
    //         Ptr<Node> srcTorNode = n.Get(srcTorId);
    //         Ptr<SwitchNode> srcTor = DynamicCast<SwitchNode>(srcTorNode);  // switch
    //         std::map<uint32_t, std::set<uint32_t> > RoutingTable = srcTor->m_mmu->m_ecmpRouting.m_ecmpRoutingTable;
        
    //         uint32_t dstAddress = serverAddress[dstServerNode->GetId()].Get();
    //         uint32_t dstTorId = Settings::hostIp2SwitchId[dstAddress];
    //         Ptr<Node> dstTorNode = n.Get(dstTorId);
    //         Ptr<SwitchNode> dstTor = DynamicCast<SwitchNode>(dstTorNode);  // switch
    //         std::set<uint32_t> pathIds= RoutingTable[dstTorId];
    //         uint32_t selectedPath = 0;
    //         uint32_t selectedPathRate = 0;
    //         for(auto pathId : pathIds)//起始地到目的地的路径列表
    //         {
    //             std::vector<double> bwVec;
    //             uint32_t hostId = srcServerNode->GetId();
    //             Ptr<SwitchNode> curNode = srcTor;
    //             uint32_t pktType = 1;//数据报
    //             double hostTorRate = DynamicCast<QbbNetDevice>(srcServerNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000 / 8;
    //             bwVec.push_back(hostTorRate);
    //             for(uint32_t k = 0 ;k<5;k++){
    //                 if(k==0){
    //                     double realBWTor = curNode->GetTorRate(hostId);
    //                     if(realBWTor >0 ){
    //                         bwVec.push_back(realBWTor);
    //                     }
    //                 }else{
    //                     double realBWPkt = curNode->GetPktRate(pktType);
    //                     if(realBWPkt>0 ){
    //                         bwVec.push_back(realBWPkt);
    //                     }
    //                 }
    //                 //获取每个路径的实时速率
    //                 uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
    //                 Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
    //                 Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
                   
    //                 bwVec.push_back(dev->GetDataRate().GetBitRate()/ 1000000000 / 8);//每条链路的带宽
                    
    //                 Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
    //                 if(devChannel == dev ){
    //                     devChannel =   channel->GetDevice(1);
    //                 }
    //                 Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
    //                 // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
    //                 curNode = nextNode;
    //                 if(nextNode->GetId() == dstTorId){
    //                     //获取目的地和其Tor之间的带宽
    //                     double dstTorRate = DynamicCast<QbbNetDevice>(nextNode->GetDevice(1))->GetDataRate().GetBitRate()/ 1000000000 / 8;
    //                     bwVec.push_back(dstTorRate); 
    //                     break;
    //                 }
    //             }
    //             //计算该条路径的等效带宽
    //             double finalBW = bwVec[std::min_element(bwVec.begin(),bwVec.end()) - bwVec.begin()];
    //             Ptr<NetworkPath> networkPath = (networkMonitor->pathMap[pathKey])[pathId];
    //             // networkPath->id = pathId;
    //             // networkPath->src = i;
    //             // networkPath->dst = j;
    //             networkPath->velocity = finalBW;
    //             // pathList.push_back(networkPath);
    //         }
    //     }

    // }
    // networkMonitor->pathList = pathList;
    // networkMonitor->pathNum  = pathList.size();
    // networkMonitor->convertToMap();
    // scheduleRDMA->network = networkMonitor;

    clock_t begint, endt;
	begint = clock();
    std::vector<Ptr<WQE>> finishedWQEs = scheduleRDMA->schedule();
    endt = clock();
    for(auto wqe : finishedWQEs){
        // uint32_t src = wqe->src;
        // uint32_t dst = wqe->dst;
        // uint32_t pg = wqe->pg;
        // uint32_t pathId = wqe->targetPath->id;
        // // uint32_t pg = wqe->targetPath->id;
        // uint32_t target_len = wqe->size;
        // wqe->sport += pathId; //pathId和sport融合
        // uint32_t sport =  wqe->sport;
        // uint32_t dport = wqe->dport;
        // RdmaClientHelper clientHelper(
        //     pg, serverAddress[src], serverAddress[dst], sport, dport, target_len,
        //     has_win ? (global_t == 1 ? maxBdp : pairBdp[n.Get(src)][n.Get(dst)]) : 0,
        //     global_t == 1 ? maxRtt : pairRtt[n.Get(src)][n.Get(dst)]);
        // clientHelper.SetAttribute("StatFlowID", IntegerValue(wqe->id));
        // clientHelper.SetAttribute("PathID", IntegerValue(pathId));
        // ApplicationContainer appCon = clientHelper.Install(n.Get(src));  // SRC 
        // appCon.Start(Time(wqe->startTime));
        // appCon.Stop(Seconds(100.0));
        
        // Simulator::Schedule(Time(max(wqe->startTime - Simulator::Now().GetTimeStep(), long(0)) ), &WQEStartSimulation,wqe);
        Time startTime = NanoSeconds(wqe->startTime);
        if(startTime>Simulator::Now()){
            startTime = startTime - Simulator::Now();
        }else{
            startTime = Seconds(0);
        }
        Simulator::Schedule( startTime, &WQEStartSimulation,wqe);
    }
    double timeCost = (double)(endt - begint) / CLOCKS_PER_SEC;
    if(finishedWQEs.size()>0){
        // std::cout << Simulator::Now() <<": node "<<scheduleRDMA->node->GetId()<<" WQE num: " <<finishedWQEs.size()<<" ScheduleRDMA time cost: " << timeCost << "\n";
    }
    if(scheduleRDMA->WQEs.size()>0 || scheduleRDMA->arrivedWQEs.size()>0){
        // Simulator::Schedule(MicroSeconds(timeCost * 1000000), &ScheduleSimulator,scheduleRDMA);
        Simulator::Schedule(MicroSeconds(1), &ScheduleSimulator,scheduleRDMA);
        // uint32_t sleepTime = ceil(log10(scheduleRDMA->arrivedWQEs.size()));
        // sleepTime = sleepTime==0?1:sleepTime;
        // Simulator::Schedule(MicroSeconds(sleepTime), &ScheduleSimulator,scheduleRDMA);
    }
}



/**
 * @brief Set the Routing Entries object
 */
void SetRoutingEntries() {
  // For each node.
  for (auto i = nextHop.begin(); i != nextHop.end(); i++) {
      Ptr<Node> node = i->first;
      auto &table = i->second;
      for (auto j = table.begin(); j != table.end(); j++) {
          // The destination node.
          Ptr<Node> dst = j->first;
          // The IP address of the dst.
          Ipv4Address dstAddr = dst->GetObject<Ipv4>()->GetAddress(1, 0).GetLocal();
          // The next hops towards the dst.
          vector<Ptr<Node>> nexts = j->second;
          for (int k = 0; k < (int)nexts.size(); k++) {
              Ptr<Node> next = nexts[k];
              uint32_t interface = nbr2if[node][next].idx;
              if (node->GetNodeType() == 1)
                  DynamicCast<SwitchNode>(node)->AddTableEntry(dstAddr, interface);
              else {
                  node->GetObject<RdmaDriver>()->m_rdma->AddTableEntry(dstAddr, interface);
              }
          }
      }
  }
}

/**
 * @brief Conga timeout number recording
 */
void conga_history_print() {
  std::cout << "\n------------CONGA History---------------" << std::endl;
  std::cout << "Number of flowlet's timeout:" << CongaRouting::nFlowletTimeout
            << "Conga's timeout: " << conga_flowletTimeout << std::endl;
}

/**
* @brief Letflow timeout number recording
*/
void letflow_history_print() {
  std::cout << "\n------------Letflow History---------------" << std::endl;
  std::cout << "Number of flowlet's timeout:" << LetflowRouting::nFlowletTimeout
            << "\nLetflow's timeout: " << letflow_flowletTimeout << std::endl;
}

/**
* @brief Conweave rerouting/VOQ number recording
*/
void conweave_history_print() {
  // Conweave params
  std::cout << "\n------ConWeave parameters-----" << std::endl;
  std::cout << "Param - extraReplyDeadline:" << conweave_extraReplyDeadline << std::endl;
  std::cout << "Param - extraVOQFlushTime:" << conweave_extraVOQFlushTime << std::endl;
  std::cout << "Param - txExpiryTime:" << conweave_txExpiryTime << std::endl;
  std::cout << "Param - defaultVOQWaitingTime:" << conweave_defaultVOQWaitingTime << std::endl;
  std::cout << "Param - pathPauseTime:" << conweave_pathPauseTime << std::endl;
  std::cout << "Param - pathAwareRerouting:" << conweave_pathAwareRerouting << std::endl;

  std::cout << "\n------------ConWeave History---------------" << std::endl;
  std::cout << "Number of INIT's Reply sent (RTT_REPLY):" << ConWeaveRouting::m_nReplyInitSent
            << "\nNumber of Timely RTT_REPLY (INIT's Reply):" << ConWeaveRouting::m_nTimelyInitReplied
            << "\nNumber of TAIL's Reply Sent (CLEAR):" << ConWeaveRouting::m_nReplyTailSent
            << "\nNumber of Timely CLEAR (TAIL's Reply):" << ConWeaveRouting::m_nTimelyTailReplied
            << "\nNumber of NOTIFY Sent:" << ConWeaveRouting::m_nNotifySent
            << "\nNumber of Rerouting:" << ConWeaveRouting::m_nReRoute
            << "\nNumber of OoO enqueued pkts:" << ConWeaveRouting::m_nOutOfOrderPkts
            << "\nNumber of VOQ Flush Total:" << ConWeaveRouting::m_nFlushVOQTotal
            << "\nNumber of VOQ Flush From History:" << ConWeaveRouting::m_historyVOQSize.size()
            << "\nNumber of VOQ Flush by TAIL:" << ConWeaveRouting::m_nFlushVOQByTail
            << std::endl;

  std::cout << "--------------------------" << std::endl;

  /** VOQ: Sanity check*/
  for (size_t ToRId = 0; ToRId < Settings::node_num; ToRId++) {
      Ptr<Node> node = n.Get(ToRId);
      if (node->GetNodeType() == 1) {  // switches
          auto swNode = DynamicCast<SwitchNode>(n.Get(ToRId));
          if (swNode->m_isToR) {  // TOR switch
              uint32_t num_remained_voq = swNode->m_mmu->m_conweaveRouting.GetNumVOQ();
              if (num_remained_voq > 0) {
                  printf("*******************************\n");
                  printf("*** WARNING - Tor Sw (%lu) - VOQ (num=%u) is not flushed yet!! ***\n",
                         ToRId, num_remained_voq);
                  printf(
                      " -- Probably the history print is too early so simulation might not be "
                      "finished?");
                  printf("********************************\n");
              }
          }
      }
  }

  /** Get ConWeave Flush Time Estimation Error */
  if (0) {
      // sanity check - extraVOQFlushTime must be large enough to get accuracy
      assert(conweave_extraVOQFlushTime >= MicroSeconds(128) && "PARAMETER ERROR!!");

      std::cout << "\n--------------------------" << std::endl;
      std::cout << "Extracting ConWeave Estimation Error Data..." << std::endl;
      est_error_output = fopen(est_error_output_file.c_str(), "w");
      for (auto x : ConWeaveVOQ::m_flushEstErrorhistory) {
          fprintf(est_error_output, "%d\n", x);
      }
      ConWeaveVOQ::m_flushEstErrorhistory.clear();
      std::cout << "---------D O N E---------" << std::endl;
  }
}

/**
 * @brief Stop simulation in the middle (when almost all flows are done).
 * This function allows to finish simulation quickly when all messages are sent.
 */
void stop_simulation_middle() {
    uint32_t target_flow_num = flow_num - 0;  // can be lower than flownum
    if (Settings::cnt_finished_flows >= target_flow_num) {
        std::cout << "\n*** Simulator is enforced to be finished, finished so far: "
                  << Settings::cnt_finished_flows << "/ total: " << target_flow_num
                  << ", Time:" << Simulator::Now() << std::endl;

        // schedule conga timeout monitor
        if (lb_mode == 3) {  // CONGA
            conga_history_print();
        }
        if (lb_mode == 6) {  // LETFLOW
            letflow_history_print();
        }
        if (lb_mode == 9) {  // CONWEAVE
            conweave_history_print();
        }
        Simulator::Stop(NanoSeconds(1));  // finish soon, stop this schedule (NECESSARY!)
        return;
    }

    Simulator::Schedule(MicroSeconds(100), &stop_simulation_middle);  // check every 100us
}

/**
 * @brief take down the link between a and b, and redo the routing
 */
void TakeDownLink(NodeContainer n, Ptr<Node> a, Ptr<Node> b) {
  if (!nbr2if[a][b].up) return;
  // take down link between a and b
  nbr2if[a][b].up = nbr2if[b][a].up = false;
  nextHop.clear();
  CalculateRoutes(n);
  // clear routing tables
  for (uint32_t i = 0; i < n.GetN(); i++) {
      if (n.Get(i)->GetNodeType() == 1)
          DynamicCast<SwitchNode>(n.Get(i))->ClearTable();
      else
          n.Get(i)->GetObject<RdmaDriver>()->m_rdma->ClearTable();
  }
  DynamicCast<QbbNetDevice>(a->GetDevice(nbr2if[a][b].idx))->TakeDown();
  DynamicCast<QbbNetDevice>(b->GetDevice(nbr2if[b][a].idx))->TakeDown();
  // reset routing table
  SetRoutingEntries();

  // redistribute qp on each host
  for (uint32_t i = 0; i < n.GetN(); i++) {
      if (n.Get(i)->GetNodeType() == 0)
          n.Get(i)->GetObject<RdmaDriver>()->m_rdma->RedistributeQp();
  }
}

/**
 * @brief TOR Switch monitoring
 * - VOQ number and uplink throughput at switches
 * - the number of active connections at RNICS
 */
void periodic_monitoring(FILE *fout_voq, FILE *fout_voq_detail, FILE *fout_uplink, FILE *fout_conn,
  uint32_t *lb_mode) 
{
  uint32_t lb_mode_val = *lb_mode;
  uint64_t now = Simulator::Now().GetNanoSeconds();
  for (const auto &tor2If : torId2UplinkIf) {  // for each TOR switches
    Ptr<Node> node = n.Get(tor2If.first);    // tor id
    auto swNode = DynamicCast<SwitchNode>(node);
    assert(swNode->m_isToR == true);  // sanity check

    if (lb_mode_val == 9) {  // Conweave
      // monitor VOQ number per switch <time, ToRId, #VOQ, #Pkts>
      uint32_t nVOQ = swNode->m_mmu->m_conweaveRouting.GetNumVOQ();
      uint32_t nVolumeVOQ = swNode->m_mmu->m_conweaveRouting.GetVolumeVOQ();
      fprintf(fout_voq, "%lu,%u,%u,%u\n", now, tor2If.first, nVOQ, nVolumeVOQ);

      // monitor VOQ per destination IP <time, dstip, #VOQ, #Pkts>
      std::unordered_map<uint32_t, std::pair<uint32_t, uint32_t>> dip_to_nvoq_npkt;
      for (auto voq : swNode->m_mmu->m_conweaveRouting.GetVOQMap()) 
      {
        auto &nvoq_npkt = dip_to_nvoq_npkt[voq.second.getDIP()];
        nvoq_npkt.first += 1;
        nvoq_npkt.second += voq.second.getQueueSize();
      }
      for (auto x : dip_to_nvoq_npkt) 
      {
        fprintf(fout_voq_detail, "%lu,%u,%u,%u\n", now, x.first, x.second.first,
        x.second.second);
      }
    }

    // common: monitor TOR's uplink to measure load balancing performance
    for (const auto &iface : tor2If.second) {
      // monitor uplink txBytes <time, ToRId, OutDev, Bytes>
      uint64_t uplink_txbyte = swNode->GetTxBytesOutDev(iface);
      fprintf(fout_uplink, "%lu,%u,%u,%lu\n", now, tor2If.first, iface, uplink_txbyte);
    }
  }

  // common: get number of concurrent connections at each server
  for (uint32_t i = 0; i < Settings::node_num; i++) {
    if (n.Get(i)->GetNodeType() == 0) {  // is server
      Ptr<Node> server = n.Get(i);
      Ptr<RdmaDriver> rdmaDriver = server->GetObject<RdmaDriver>();
      Ptr<RdmaHw> rdmaHw = rdmaDriver->m_rdma;
      // monitor total/active QP number <time, serverId, #ExistingQP, #ActiveQP>
      uint64_t nQP = rdmaHw->m_qpMap.size();
      uint64_t nActiveQP = 0;
      for (auto qp : rdmaHw->m_qpMap) {
        if (qp.second->GetBytesLeft() > 0) 
        {  
          // conns with bytes left
          nActiveQP++;
        }
      }
      fprintf(fout_conn, "%lu,%u,%lu,%lu\n", now, i, nQP, nActiveQP);
    }
  }

  if (Simulator::Now() < Seconds(flowgen_stop_time + 0.05)) 
  {
    // recursive callback
    Simulator::Schedule(NanoSeconds(switch_mon_interval), &periodic_monitoring, fout_voq,
        fout_voq_detail, fout_uplink, fout_conn, lb_mode);  // every 10us
  }
  return;
}

/**
 * @brief TOR Switch monitoring
 * - VOQ number and uplink throughput at switches
 * - the number of active connections at RNICS
 */
void queueLen_monitoring(FILE *fout_queueLen) 
  {
    uint64_t now = Simulator::Now().GetNanoSeconds();
    uint32_t indev_30_27 = Settings::nbr2id[30][27];//inDev
    uint32_t indev_30_28 = Settings::nbr2id[30][28];//inDev
    uint32_t indev_31_27 = Settings::nbr2id[31][27];//inDev
    uint32_t indev_31_28 = Settings::nbr2id[31][28];//inDev
    Ptr<Node> node30 = n.Get(30);    // tor id
    Ptr<Node> node31 = n.Get(31);    // tor id
    auto swNode30 = DynamicCast<SwitchNode>(node30);
    auto swNode31 = DynamicCast<SwitchNode>(node31);
    uint32_t queueLen_30_27 = swNode30->m_mmu->GetUsedPortBytes(indev_30_27);
    uint32_t queueLen_30_28 = swNode30->m_mmu->GetUsedPortBytes(indev_30_28);
    uint32_t queueLen_31_27 = swNode31->m_mmu->GetUsedPortBytes(indev_31_27);
    uint32_t queueLen_31_28 = swNode31->m_mmu->GetUsedPortBytes(indev_31_28);
    fprintf(fout_queueLen, "%lu,%u,%u,%u\n", now, 30, queueLen_30_27, queueLen_30_28);
    fprintf(fout_queueLen, "%lu,%u,%u,%u\n", now, 31, queueLen_31_27, queueLen_31_28);

    if (Simulator::Now() < Seconds(flowgen_stop_time + 0.05)) 
    {
      // recursive callback
      Simulator::Schedule(NanoSeconds(switch_mon_interval/10), &queueLen_monitoring, fout_queueLen);  // every 10us
    }
    return;
  }
// double PathConfig(Ptr<Node> srcNode, Ptr<Node> dstNode, Ptr<NetworkMonitor> networkMonitor)
// {
//     assert(srcNode->GetNodeType()==0 && dstNode->GetNodeType()==0);
//     uint32_t srcAddress = serverAddress[srcNode->GetId()].Get();
//     uint32_t srcTorId = Settings::hostIp2SwitchId[srcAddress];
//     Ptr<Node> srcTorNode = n.Get(srcTorId);
//     Ptr<SwitchNode> srcTor = DynamicCast<SwitchNode>(srcTorNode);  // switch
//     std::map<uint32_t, std::set<uint32_t> > RoutingTable = srcTor->m_mmu->m_ecmpRouting.m_ecmpRoutingTable;

//     uint32_t dstAddress = serverAddress[dstNode->GetId()].Get();
//     uint32_t dstTorId = Settings::hostIp2SwitchId[dstAddress];
//     Ptr<Node> dstTorNode = n.Get(dstTorId);
//     Ptr<SwitchNode> dstTor = DynamicCast<SwitchNode>(dstTorNode);  // switch
//     std::set<uint32_t> pathIds= RoutingTable[dstTorId];
//     uint32_t selectedPath = 0;
//     uint32_t selectedPathRate = 0;
//     for(auto pathId : pathIds)//起始地到目的地的路径列表
//     {
//         std::vector<double> bwVec;
//         uint32_t hostId = srcNode->GetId();
//         Ptr<SwitchNode> curNode = srcTor;
//         uint32_t pktType = 1;//数据报
//         double hostTorRate = DynamicCast<QbbNetDevice>(srcNode->GetDevice(1))->GetDataRate().GetBitRate();
//         bwVec.push_back(hostTorRate);
//         for(uint32_t k = 0 ;k<4;k++){
//             if(k==0){
//                 double realBWTor = curNode->GetTorRate(hostId);
//                 if(realBWTor >0 ){
//                     bwVec.push_back(realBWTor);
//                 }
//             }else{
//                 double realBWPkt = curNode->GetPktRate(pktType);
//                 if(realBWPkt>0 ){
//                     bwVec.push_back(realBWPkt);
//                 }
//             }
//             //获取每个路径的实时速率
//             uint32_t outDev = curNode->m_mmu->m_ecmpRouting.GetOutPortFromPath(pathId, k);//对于这条路径上第k个交换机节点，获取这条路径的下一个出口
//             Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(curNode->GetDevice(outDev));
//             Ptr<QbbChannel> channel = DynamicCast<QbbChannel>(dev->GetChannel());
           
//             bwVec.push_back(dev->GetDataRate().GetBitRate());//每条链路的带宽

//             Ptr<NetDevice> devChannel =   (channel->GetDevice(0));
//             if(devChannel == dev ){
//                 devChannel =   channel->GetDevice(1);
//             }
//             Ptr<SwitchNode> nextNode = DynamicCast<SwitchNode>(devChannel ->GetNode());
//             // std::cout<<curNode->GetId()<<" --> "<<nextNode->GetId ()<<"\n";
//             curNode = nextNode;
//             if(nextNode->GetId() == dstTorId){
//                 //获取目的地和其Tor之间的带宽
//                 double dstTorRate = DynamicCast<QbbNetDevice>(nextNode->GetDevice(1))->GetDataRate().GetBitRate();
//                 bwVec.push_back(dstTorRate); 
//                 break;
//             }
//         }
//          //计算该条路径的等效带宽
//          double finalBW = bwVec[std::min_element(bwVec.begin(),bwVec.end()) - bwVec.begin()];
//         // if(finalBW > selectedPathRate){
//         //     selectedPathRate = finalBW;
//         //     selectedPath = pathId;
//         // }
        
//     }
// }

int main (int argc, char *argv[])
{
  NS_LOG_UNCOND ("Schedule Main");
  uint32_t *workload_cdf = nullptr;
  clock_t begint, endt;
  begint = clock();
#ifndef PGO_TRAINING
  if (argc > 1)
#else
  if (true)
#endif
  {
      // Read the configuration file
      std::ifstream conf;
#ifndef PGO_TRAINING
      conf.open(argv[1]);
#else
      conf.open(PATH_TO_PGO_CONFIG);
#endif
      while (!conf.eof()) {
          std::string key;
          conf >> key;
          if (key.compare("FLOW_INPUT_FILE") == 0) {
              std::string v;
              conf >> v;
              flow_input_file = v;
              std::cerr << "FLOW_INPUT_FILE\t\t\t" << flow_input_file << "\n";
          } else if (key.compare("CNP_OUTPUT_FILE") == 0) {
              std::string v;
              conf >> v;
              cnp_output_file = v;
              std::cerr << "CNP_OUTPUT_FILE\t\t\t" << cnp_output_file << "\n";
          } else if (key.compare("EST_ERROR_MON_FILE") == 0) {
              std::string v;
              conf >> v;
              est_error_output_file = v;
              std::cerr << "EST_ERROR_MON_FILE\t\t\t" << est_error_output_file << "\n";
          } else if (key.compare("LB_MODE") == 0) {
              uint32_t v;
              conf >> v;
              lb_mode = v;
              std::cerr << "LB_MODE\t\t\t" << lb_mode << "\n";
          } else if (key.compare("SW_MONITORING_INTERVAL") == 0) {
              uint32_t v;
              conf >> v;
              switch_mon_interval = v;
              std::cerr << "SW_MONITORING_INTERVAL\t\t\t" << switch_mon_interval << "\n";
          } else if (key.compare("CONWEAVE_TX_EXPIRY_TIME") == 0) {
              uint32_t v;
              conf >> v;
              conweave_txExpiryTime = Time(MicroSeconds(v));
              std::cerr << "CONWEAVE_TX_EXPIRY_TIME\t\t\t" << conweave_txExpiryTime << "\n";
          } else if (key.compare("CONWEAVE_REPLY_TIMEOUT_EXTRA") == 0) {
              uint32_t v;
              conf >> v;
              conweave_extraReplyDeadline = Time(MicroSeconds(v));
              std::cerr << "CONWEAVE_REPLY_TIMEOUT_EXTRA\t\t\t" << conweave_extraReplyDeadline
                        << "\n";
          } else if (key.compare("CONWEAVE_EXTRA_VOQ_FLUSH_TIME") == 0) {
              uint32_t v;
              conf >> v;
              conweave_extraVOQFlushTime = Time(MicroSeconds(v));
              std::cerr << "CONWEAVE_EXTRA_VOQ_FLUSH_TIME\t\t\t" << conweave_extraVOQFlushTime
                        << "\n";
          } else if (key.compare("CONWEAVE_PATH_PAUSE_TIME") == 0) {
              uint32_t v;
              conf >> v;
              conweave_pathPauseTime = Time(MicroSeconds(v));
              std::cerr << "CONWEAVE_PATH_PAUSE_TIME\t\t\t" << conweave_pathPauseTime << "\n";
          } else if (key.compare("CONWEAVE_DEFAULT_VOQ_WAITING_TIME") == 0) {
              uint32_t v;
              conf >> v;
              conweave_defaultVOQWaitingTime = Time(MicroSeconds(v));
              std::cerr << "CONWEAVE_DEFAULT_VOQ_WAITING_TIME\t\t\t"
                        << conweave_defaultVOQWaitingTime << "\n";
          } else if (key.compare("ENABLE_PFC") == 0) {
              uint32_t v;
              conf >> v;
              enable_pfc = v;
              if (enable_pfc)
                  std::cerr << "ENABLE_PFC\t\t\t"
                            << "Yes"
                            << "\n";
              else
                  std::cerr << "ENABLE_PFC\t\t\t"
                            << "No"
                            << "\n";
          } else if (key.compare("ENABLE_QCN") == 0) {
              uint32_t v;
              conf >> v;
              enable_qcn = v;
              if (enable_qcn)
                  std::cerr << "ENABLE_QCN\t\t\t"
                            << "Yes"
                            << "\n";
              else
                  std::cerr << "ENABLE_QCN\t\t\t"
                            << "No"
                            << "\n";
          } else if (key.compare("USE_DYNAMIC_PFC_THRESHOLD") == 0) {
              uint32_t v;
              conf >> v;
              use_dynamic_pfc_threshold = v;
              if (use_dynamic_pfc_threshold)
                  std::cerr << "USE_DYNAMIC_PFC_THRESHOLD\t"
                            << "Yes"
                            << "\n";
              else
                  std::cerr << "USE_DYNAMIC_PFC_THRESHOLD\t"
                            << "No"
                            << "\n";
          } else if (key.compare("CLAMP_TARGET_RATE") == 0) {
              uint32_t v;
              conf >> v;
              clamp_target_rate = v;
              if (clamp_target_rate)
                  std::cerr << "CLAMP_TARGET_RATE\t\t"
                            << "Yes"
                            << "\n";
              else
                  std::cerr << "CLAMP_TARGET_RATE\t\t"
                            << "No"
                            << "\n";
          } else if (key.compare("PAUSE_TIME") == 0) {
              double v;
              conf >> v;
              pause_time = v;
              std::cerr << "PAUSE_TIME\t\t\t" << pause_time << "\n";
          } else if (key.compare("DATA_RATE") == 0) {
              std::string v;
              conf >> v;
              data_rate = v;
              std::cerr << "DATA_RATE\t\t\t" << data_rate << "\n";
          } else if (key.compare("LINK_DELAY") == 0) {
              std::string v;
              conf >> v;
              link_delay = v;
              std::cerr << "LINK_DELAY\t\t\t" << link_delay << "\n";
          } else if (key.compare("PACKET_PAYLOAD_SIZE") == 0) {
              uint32_t v;
              conf >> v;
              packet_payload_size = v;
              std::cerr << "PACKET_PAYLOAD_SIZE\t\t" << packet_payload_size << "\n";
          } else if (key.compare("L2_CHUNK_SIZE") == 0) {
              uint32_t v;
              conf >> v;
              l2_chunk_size = v;
              std::cerr << "L2_CHUNK_SIZE\t\t\t" << l2_chunk_size << "\n";
          } else if (key.compare("L2_ACK_INTERVAL") == 0) {
              uint32_t v;
              conf >> v;
              l2_ack_interval = v;
              std::cerr << "L2_ACK_INTERVAL\t\t\t" << l2_ack_interval << "\n";
          } else if (key.compare("L2_BACK_TO_ZERO") == 0) {
              uint32_t v;
              conf >> v;
              l2_back_to_zero = v;
              if (l2_back_to_zero)
                  std::cerr << "L2_BACK_TO_ZERO\t\t\t"
                            << "Yes"
                            << "\n";
              else
                  std::cerr << "L2_BACK_TO_ZERO\t\t\t"
                            << "No"
                            << "\n";
          } else if (key.compare("TOPOLOGY_FILE") == 0) {
              std::string v;
              conf >> v;
              topology_file = v;
              std::cerr << "TOPOLOGY_FILE\t\t\t" << topology_file << "\n";
          } else if (key.compare("FLOW_FILE") == 0) {
              std::string v;
              conf >> v;
              flow_file = v;
              std::cerr << "FLOW_FILE\t\t\t" << flow_file << "\n";
          } else if (key.compare("FLOWGEN_START_TIME") == 0) {
              double v;
              conf >> v;
              flowgen_start_time = v;
              qlen_mon_start = v;
              qlen_mon_end = v;
              cnp_mon_start = v;
              irn_mon_start = v;
              std::cerr << "FLOWGEN_START_TIME\t\t" << flowgen_start_time << "\n";
          } else if (key.compare("FLOWGEN_STOP_TIME") == 0) {
              double v;
              conf >> v;
              flowgen_stop_time = v;
              std::cerr << "FLOWGEN_STOP_TIME\t\t" << flowgen_stop_time << "\n";
          } else if (key.compare("ALPHA_RESUME_INTERVAL") == 0) {
              double v;
              conf >> v;
              alpha_resume_interval = v;
              std::cerr << "ALPHA_RESUME_INTERVAL\t\t" << alpha_resume_interval << "\n";
          } else if (key.compare("RP_TIMER") == 0) {
              double v;
              conf >> v;
              rp_timer = v;
              std::cerr << "RP_TIMER\t\t\t" << rp_timer << "\n";
          } else if (key.compare("EWMA_GAIN") == 0) {
              double v;
              conf >> v;
              ewma_gain = v;
              std::cerr << "EWMA_GAIN\t\t\t" << ewma_gain << "\n";
          } else if (key.compare("FAST_RECOVERY_TIMES") == 0) {
              uint32_t v;
              conf >> v;
              fast_recovery_times = v;
              std::cerr << "FAST_RECOVERY_TIMES\t\t" << fast_recovery_times << "\n";
          } else if (key.compare("RATE_AI") == 0) {
              std::string v;
              conf >> v;
              rate_ai = v;
              std::cerr << "RATE_AI\t\t\t\t" << rate_ai << "\n";
          } else if (key.compare("RATE_HAI") == 0) {
              std::string v;
              conf >> v;
              rate_hai = v;
              std::cerr << "RATE_HAI\t\t\t" << rate_hai << "\n";
          } else if (key.compare("ERROR_RATE_PER_LINK") == 0) {
              double v;
              conf >> v;
              error_rate_per_link = v;
              std::cerr << "ERROR_RATE_PER_LINK\t\t" << error_rate_per_link << "\n";
          } else if (key.compare("CC_MODE") == 0) {
              conf >> cc_mode;
              std::cerr << "CC_MODE\t\t" << cc_mode << '\n';          
          } else if (key.compare("SCHEDULE_MODE") == 0) {
              conf >> schedule_mode;
              std::cerr << "SCHEDULE_MODE\t\t" << schedule_mode << '\n';
          } else if (key.compare("W_MIN") == 0) {
              conf >> w_min;
              std::cerr << "W_MAX\t\t" << w_min << '\n';
          }else if (key.compare("W_MAX") == 0) {
              conf >> w_max;
              std::cerr << "W_MAX\t\t" << w_max << '\n';
          }else if (key.compare("RATE_DECREASE_INTERVAL") == 0) {
              double v;
              conf >> v;
              rate_decrease_interval = v;
              std::cerr << "RATE_DECREASE_INTERVAL\t\t" << rate_decrease_interval << "\n";
          } else if (key.compare("MIN_RATE") == 0) {
              conf >> min_rate;
              std::cerr << "MIN_RATE\t\t" << min_rate << "\n";
          } else if (key.compare("FCT_OUTPUT_FILE") == 0) {
              conf >> fct_output_file;
              std::cerr << "FCT_OUTPUT_FILE\t\t" << fct_output_file << '\n';
          }else if (key.compare("WQE_OUTPUT_FILE") == 0) {
            conf >> wqe_output_file;
            std::cerr << "WQE_OUTPUT_FILE\t\t" << wqe_output_file << '\n';
          }else if (key.compare("SCHEDULE_OUTPUT_FILE") == 0) {
            conf >> schedule_output_file;
            std::cerr << "SCHEDULE_OUTPUT_FILE\t\t" << schedule_output_file << '\n';
          }else if (key.compare("QUEUELEN_OUTPUT_FILE") == 0) {
            conf >> queueLen_output_file;
            std::cerr << "QUEUELEN_OUTPUT_FILE\t\t" << queueLen_output_file << '\n';
          }else if (key.compare("HAS_WIN") == 0) {
              conf >> has_win;
              std::cerr << "HAS_WIN\t\t" << has_win << "\n";
          } else if (key.compare("GLOBAL_T") == 0) {
              conf >> global_t;
              std::cerr << "GLOBAL_T\t\t" << global_t << '\n';
          } else if (key.compare("MI_THRESH") == 0) {
              conf >> mi_thresh;
              std::cerr << "MI_THRESH\t\t" << mi_thresh << '\n';
          } else if (key.compare("VAR_WIN") == 0) {
              uint32_t v;
              conf >> v;
              var_win = v;
              std::cerr << "VAR_WIN\t\t" << v << '\n';
          } else if (key.compare("FAST_REACT") == 0) {
              uint32_t v;
              conf >> v;
              fast_react = v;
              std::cerr << "FAST_REACT\t\t" << v << '\n';
          } else if (key.compare("U_TARGET") == 0) {
              conf >> u_target;
              std::cerr << "U_TARGET\t\t" << u_target << '\n';
          } else if (key.compare("INT_MULTI") == 0) {
              conf >> int_multi;
              std::cerr << "INT_MULTI\t\t\t\t" << int_multi << '\n';
          } else if (key.compare("RATE_BOUND") == 0) {
              uint32_t v;
              conf >> v;
              rate_bound = v;
              std::cerr << "RATE_BOUND\t\t" << rate_bound << '\n';
          } else if (key.compare("DCTCP_RATE_AI") == 0) {
              conf >> dctcp_rate_ai;
              std::cerr << "DCTCP_RATE_AI\t\t\t\t" << dctcp_rate_ai << "\n";
          } else if (key.compare("PFC_OUTPUT_FILE") == 0) {
              conf >> pfc_output_file;
              std::cerr << "PFC_OUTPUT_FILE\t\t\t\t" << pfc_output_file << '\n';
          } else if (key.compare("LINK_DOWN") == 0) {
              conf >> link_down_time >> link_down_A >> link_down_B;
              std::cerr << "LINK_DOWN\t\t\t\t" << link_down_time << ' ' << link_down_A << ' '
                        << link_down_B << '\n';
          } else if (key.compare("KMAX_MAP") == 0) {
              int n_k;
              conf >> n_k;
              std::cerr << "KMAX_MAP\t\t\t\t";
              for (int i = 0; i < n_k; i++) {
                  uint64_t rate;
                  uint32_t k;
                  conf >> rate >> k;
                  rate2kmax[rate] = k;
                  std::cerr << ' ' << rate << ' ' << k;
              }
              std::cerr << '\n';
          } else if (key.compare("KMIN_MAP") == 0) {
              int n_k;
              conf >> n_k;
              std::cerr << "KMIN_MAP\t\t\t\t";
              for (int i = 0; i < n_k; i++) {
                  uint64_t rate;
                  uint32_t k;
                  conf >> rate >> k;
                  rate2kmin[rate] = k;
                  std::cerr << ' ' << rate << ' ' << k;
              }
              std::cerr << '\n';
          } else if (key.compare("PMAX_MAP") == 0) {
              int n_k;
              conf >> n_k;
              std::cerr << "PMAX_MAP\t\t\t\t";
              for (int i = 0; i < n_k; i++) {
                  uint64_t rate;
                  double p;
                  conf >> rate >> p;
                  rate2pmax[rate] = p;
                  std::cerr << ' ' << rate << ' ' << p;
              }
              std::cerr << '\n';
          } else if (key.compare("BUFFER_SIZE") == 0) {
              conf >> buffer_size;
              std::cerr << "BUFFER_SIZE\t\t\t\t" << buffer_size << '\n';
          } else if (key.compare("CNP_INTERVAL") == 0) {
              conf >> cnp_interval;
              std::cerr << "CNP_INTERVAL\t\t\t\t" << cnp_interval << '\n';
          }else if (key.compare("QLEN_MON_FILE") == 0) {
              conf >> qlen_mon_file;
              std::cerr << "QLEN_MON_FILE\t\t\t\t" << qlen_mon_file << '\n';
          } else if (key.compare("VOQ_MON_FILE") == 0) {
              conf >> voq_mon_file;
              std::cerr << "VOQ_MON_FILE\t\t\t\t" << voq_mon_file << '\n';
          } else if (key.compare("VOQ_MON_DETAIL_FILE") == 0) {
              conf >> voq_mon_detail_file;
              std::cerr << "VOQ_MON_DETAIL_FILE\t\t\t\t" << voq_mon_detail_file << '\n';
          } else if (key.compare("UPLINK_MON_FILE") == 0) {
              conf >> uplink_mon_file;
              std::cerr << "UPLINK_MON_FILE\t\t\t\t" << uplink_mon_file << '\n';
          } else if (key.compare("CONN_MON_FILE") == 0) {
              conf >> conn_mon_file;
              std::cerr << "CONN_MON_FILE\t\t\t\t" << conn_mon_file << '\n';
          } else if (key.compare("QLEN_MON_START") == 0) {
              conf >> qlen_mon_start;
              std::cerr << "QLEN_MON_START\t\t\t\t" << qlen_mon_start << '\n';
          } else if (key.compare("QLEN_MON_END") == 0) {
              conf >> qlen_mon_end;
              std::cerr << "QLEN_MON_END\t\t\t\t" << qlen_mon_end << '\n';
          } else if (key.compare("MULTI_RATE") == 0) {
              int v;
              conf >> v;
              multi_rate = v;
              std::cerr << "MULTI_RATE\t\t\t\t" << multi_rate << '\n';
          } else if (key.compare("SAMPLE_FEEDBACK") == 0) {
              int v;
              conf >> v;
              sample_feedback = v;
              std::cerr << "SAMPLE_FEEDBACK\t\t\t\t" << sample_feedback << '\n';
          } else if (key.compare("LOAD") == 0) {
              double v;
              conf >> v;
              load = v;
              std::cerr << "LOAD\t\t\t" << load << "\n";
          } else if (key.compare("ENABLE_IRN") == 0) {
              bool v;
              conf >> v;
              enable_irn = v;
              std::cerr << "ENABLE_IRN\t\t" << enable_irn << "\n";
          } else if (key.compare("RANDOM_SEED") == 0) {
              int v;
              conf >> v;
              random_seed = v;
              std::cerr << "RANDOM_SEED\t\t\t" << random_seed << "\n";
          }

          fflush(stdout);
      }
      conf.close();

  } else {
      std::cerr << "Error: require a config file\n";
      fflush(stdout);
      return 1;
  }

  /******************* READING CONFIG FILE IS DONE ***********************/

  /**
   * Activate ns3 logging
   */
  LogComponentEnable("Schedule-Main", LOG_LEVEL_DEBUG);

  /**
   * @brief Random seed setup
   */
  NS_LOG_INFO("Initialize random seed: " << random_seed);
  srand((unsigned)random_seed);
  SeedManager::SetSeed(random_seed);

  /**
   * @brief PFC/QCN setup
   */
  bool dynamicth = use_dynamic_pfc_threshold;
  Config::SetDefault("ns3::QbbNetDevice::PauseTime", UintegerValue(pause_time));
  Config::SetDefault("ns3::QbbNetDevice::QcnEnabled", BooleanValue(enable_qcn));
  Config::SetDefault("ns3::QbbNetDevice::DynamicThreshold", BooleanValue(dynamicth));
  Config::SetDefault("ns3::QbbNetDevice::QbbEnabled", BooleanValue(enable_pfc));

  if (cc_mode != 1 && lb_mode == 9) {
    std::cout << "Currently, ConWeave supports only DCQCN congestion control for RDMA. \nIf "
                 "you want to extend, the reordering delay at DstTor must be considered."
              << std::endl;
    exit(1);
  }

  /**
   * @brief INT header setup
   */
  IntHop::multi = int_multi;
  // IntHeader::mode
  if (cc_mode == 7)  // timely, use ts
      IntHeader::mode = 1;
  else if (cc_mode == 3)  // hpcc, use int
      IntHeader::mode = 0;
  else  // others, no extra header
      IntHeader::mode = 5;

    /**
   * @brief open topology config, input-flows config.
   */
  topof.open(topology_file.c_str());
  flowf.open(flow_file.c_str());
  uint32_t node_num, switch_num, link_num;
  topof >> node_num >> switch_num >> link_num;
  flowf >> flow_num;

  /*-------Parameter of Settings-------*/
  Settings::node_num = node_num;
  Settings::host_num = node_num - switch_num;
  Settings::switch_num = switch_num;
  Settings::lb_mode = lb_mode;
  Settings::cc_mode = cc_mode;
  Settings::schedule_mode = schedule_mode;
  Settings::packet_payload = packet_payload_size;
  // Settings::MTU = packet_payload_size + 48;  // for simplicity
  /*------------------------------------*/

  std::vector<uint32_t> node_type(node_num, 0);
  for (uint32_t i = 0; i < switch_num; i++) {
      uint32_t sid;
      topof >> sid;
      node_type[sid] = 1;
  }
  for (uint32_t i = 0; i < node_num; i++) {
      if (node_type[i] == 0)
          n.Add(CreateObject<Node>());
      else {
          Ptr<SwitchNode> sw = CreateObject<SwitchNode>();
          n.Add(sw);
          sw->SetAttribute("EcnEnabled", BooleanValue(enable_qcn));
      }
  }
  NS_LOG_INFO("Create nodes.");

  /*----------------------------------------*/

  InternetStackHelper internet;
  internet.Install(n);  // aggregate ipv4, ipv6, udp, tcp, etc

  //
  // Assign IP to each server
  //
  for (uint32_t i = 0; i < node_num; i++) {
      if (n.Get(i)->GetNodeType() == 0) {  // is server
          serverAddress.resize(i + 1);
          serverAddress[i] = Settings::node_id_to_ip(i);
      }
  }

  NS_LOG_INFO("Create channels.");

  //
  // Explicitly create the channels required by the topology.
  //
  Ptr<RateErrorModel> rem = CreateObject<RateErrorModel>();
  Ptr<UniformRandomVariable> uv = CreateObject<UniformRandomVariable>();
  rem->SetRandomVariable(uv);
  uv->SetStream(50);
  rem->SetAttribute("ErrorRate", DoubleValue(error_rate_per_link));
  rem->SetAttribute("ErrorUnit", StringValue("ERROR_UNIT_PACKET"));

  pfc_file = fopen(pfc_output_file.c_str(), "w");

  QbbHelper qbb;
  Ipv4AddressHelper ipv4;
  std::vector<std::pair<uint32_t, uint32_t>> link_pairs;  // src, dst link pairs
  for (uint32_t i = 0; i < link_num; i++) {
      uint32_t src, dst;
      std::string data_rate, link_delay;
      double error_rate;
      topof >> src >> dst >> data_rate >> link_delay >> error_rate;

      /** ASSUME: fixed one-hop delay across network */
      assert(std::to_string(one_hop_delay) + "ns" == link_delay);

      link_pairs.push_back(std::make_pair(src, dst));
      Ptr<Node> snode = n.Get(src), dnode = n.Get(dst);

      qbb.SetDeviceAttribute("DataRate", StringValue(data_rate));
      qbb.SetChannelAttribute("Delay", StringValue(link_delay));

      if (error_rate > 0) {
          Ptr<RateErrorModel> rem = CreateObject<RateErrorModel>();
          Ptr<UniformRandomVariable> uv = CreateObject<UniformRandomVariable>();
          rem->SetRandomVariable(uv);
          uv->SetStream(50);
          rem->SetAttribute("ErrorRate", DoubleValue(error_rate));
          rem->SetAttribute("ErrorUnit", StringValue("ERROR_UNIT_PACKET"));
          qbb.SetDeviceAttribute("ReceiveErrorModel", PointerValue(rem));
      } else {
          qbb.SetDeviceAttribute("ReceiveErrorModel", PointerValue(rem));
      }

      fflush(stdout);

      // Assigne server IP
      // Note: this should be before the automatic assignment below (ipv4.Assign(d)),
      // because we want our IP to be the primary IP (first in the IP address list),
      // so that the global routing is based on our IP
      NetDeviceContainer d = qbb.Install(snode, dnode);
      if (snode->GetNodeType() == 0) {
          Ptr<Ipv4> ipv4 = snode->GetObject<Ipv4>();
          ipv4->AddInterface(d.Get(0));
          ipv4->AddAddress(1, Ipv4InterfaceAddress(serverAddress[src], Ipv4Mask(0xff000000)));
      }
      if (dnode->GetNodeType() == 0) {
          Ptr<Ipv4> ipv4 = dnode->GetObject<Ipv4>();
          ipv4->AddInterface(d.Get(1));
          ipv4->AddAddress(1, Ipv4InterfaceAddress(serverAddress[dst], Ipv4Mask(0xff000000)));
      }

      // used to create a graph of the topology
      nbr2if[snode][dnode].idx = DynamicCast<QbbNetDevice>(d.Get(0))->GetIfIndex();
      nbr2if[snode][dnode].up = true;
      nbr2if[snode][dnode].delay =
          DynamicCast<QbbChannel>(DynamicCast<QbbNetDevice>(d.Get(0))->GetChannel())
              ->GetDelay()
              .GetTimeStep();
      nbr2if[snode][dnode].bw = DynamicCast<QbbNetDevice>(d.Get(0))->GetDataRate().GetBitRate();
      nbr2if[dnode][snode].idx = DynamicCast<QbbNetDevice>(d.Get(1))->GetIfIndex();
      nbr2if[dnode][snode].up = true;
      nbr2if[dnode][snode].delay =
          DynamicCast<QbbChannel>(DynamicCast<QbbNetDevice>(d.Get(1))->GetChannel())
              ->GetDelay()
              .GetTimeStep();
      nbr2if[dnode][snode].bw = DynamicCast<QbbNetDevice>(d.Get(1))->GetDataRate().GetBitRate();
      Settings::nbr2id[snode->GetId()][dnode->GetId()] = nbr2if[snode][dnode].idx;
      Settings::nbr2id[dnode->GetId()][snode->GetId()] = nbr2if[dnode][snode].idx;
      // This is just to set up the connectivity between nodes. The IP addresses are useless
      char ipstring[16];
      Ipv4Address x;
      sprintf(ipstring, "10.%d.%d.0", i / 254 + 1, i % 254 + 1);
      ipv4.SetBase(ipstring, "255.255.255.0");
      ipv4.Assign(d);

      // setup PFC trace
      DynamicCast<QbbNetDevice>(d.Get(0))->TraceConnectWithoutContext(
        "QbbPfc", MakeBoundCallback(&get_pfc, pfc_file, DynamicCast<QbbNetDevice>(d.Get(0))));
      DynamicCast<QbbNetDevice>(d.Get(1))->TraceConnectWithoutContext(
        "QbbPfc", MakeBoundCallback(&get_pfc, pfc_file, DynamicCast<QbbNetDevice>(d.Get(1))));
  }

  std::cout << "(AVG) NIC RATE: " << get_nic_rate(n) << std::endl;

  /* Get IP address <-> NodeID pairs */
  Ipv4Address empty_ip;
  for (uint32_t i = 0; i < node_num; ++i) {
      if (n.Get(i)->GetNodeType() == 0) {  // is server
          if (serverAddress[i].IsEqual(empty_ip)) {
              printf("XXX ERROR %d\n", i);
              printf("size of serverAddress: %lu", serverAddress.size());
              NS_FATAL_ERROR("An end-host belongs to no link");
          }
      }
      Settings::hostId2IpMap[i] = serverAddress[i].Get();
      Settings::hostIp2IdMap[serverAddress[i].Get()] = i;
      nodeMap[i] = n.Get(i);
  }

  // config switch
  for (uint32_t i = 0; i < node_num; i++) {
      if (n.Get(i)->GetNodeType() == 1) {  // is switch
          Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(n.Get(i));
          uint32_t shift = 3;  // by default 1/8
          for (uint32_t j = 1; j < sw->GetNDevices(); j++) {
              Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(sw->GetDevice(j));
              // set ecn
              uint64_t rate = dev->GetDataRate().GetBitRate();
              NS_ASSERT_MSG(rate2kmin.find(rate) != rate2kmin.end(),
                            "must set kmin for each link speed");
              NS_ASSERT_MSG(rate2kmax.find(rate) != rate2kmax.end(),
                            "must set kmax for each link speed");
              NS_ASSERT_MSG(rate2pmax.find(rate) != rate2pmax.end(),
                            "must set pmax for each link speed");
              assert(rate2kmin.find(rate) != rate2kmin.end() &&
                      rate2kmax.find(rate) != rate2kmax.end() &&
                      rate2pmax.find(rate) != rate2pmax.end());
              sw->m_mmu->ConfigEcn(j, rate2kmin[rate], rate2kmax[rate], rate2pmax[rate]);
              // set pfc
              uint64_t delay =
                  DynamicCast<QbbChannel>(dev->GetChannel())->GetDelay().GetTimeStep();
              uint32_t headroom = rate * delay / 8 / 1000000000 * 2 + 2 * sw->m_mmu->MTU;//MTU:Maximum Transmission Unit
              sw->m_mmu->ConfigHdrm(j, headroom);
          }
          sw->m_mmu->ConfigNPort(sw->GetNDevices() - 1);//mmu:Memory Management Unit
          sw->m_mmu->ConfigBufferSize(buffer_size * 1024 *
                                      1024);  // default 0, specify in run.py!!
          sw->m_mmu->node_id = sw->GetId();
          NS_LOG_INFO("Node %u : Broadcom switch (%u ports / %gMB MMU)\n" %
                      (i, sw->GetNDevices() - 1, sw->m_mmu->GetMmuBufferBytes() / 1000000.));
      }
  }

  fct_output = fopen(fct_output_file.c_str(), "w");
  flow_input_stream = fopen(flow_input_file.c_str(), "w");
  if (cc_mode == 1) {
      cnp_output = fopen(cnp_output_file.c_str(), "w");
  }

  /**
 * @brief install RDMA driver (Mellanox parameters)
 *
 * [ClampTargetRate]clamp_tgt_rate (false) - when receiving a CNP, the target rate is always
 *updated to be the current rate
  *[-]clamp_tgt_rate_after_time_inc (true) - when receiving a CNP, the target rate is updated to
  *be the current rate also if the last rate increase event was due to the timer, and not only
  *due to the byte counter
  * [-]initial_alpha_value(1023) -
  * [RateDecreaseInterval]rate_reduce_monitor_period(4) - Minimal interval for rate reduction for
  *a flow. If a CNP is received during the interval, the flow rate is reduced at the beginning of
  *the next rate_reduce_monitor_period interval to (1-AlpQCNha/Gd)*CurrentRate. rpg_gd is given as
  *log2(Gd), where Gd may only be powers of 2.
  * [-]rpg_gd(11) - If an CNP is received, the flow rate is reduced at the beginning of the next
  *rate_reduce_monitor_period interval to (1-Alpha/Gd)*CurrentRate.
  * -> in this simulator, (alpha / gd) ~ 0.5 setup, initially. We do not need rpg_gd parameter.
  * [RateOnFirstCnp]rate_to_set_on_first_cnp(0) - The rate that is set for the flow, upon first
  *CNP received, in Mbps. [RPTimer]rpg_time_reset(300us) - Time counter for rate increase event
  *[FastRecoveryTimes]rpg_threshold(1) - Number of rate increase events for switching between
  *Fast Recovery, Active Increase, Hyper Active Increase modes.
  * [AlphaResumInterval]dce_tcp_rtt(1) - Window for sampling of moving average calculation of
  *alpha
  * [-]dce_tcp_g(1019) - Weight of the new sampling in moving average calculation of alpha
  * [-]rpg_byte_reset(32767) - Byte counter for rate increase event
  * [-]rpg_min_dec_fac(50) -  Maximal factor by which the rate can be reduced (2 means that the
  *new rate can be divided by 2 at maximum)
  */

  // manually type BDP
  std::map<std::string, uint32_t> topo2bdpMap;
  topo2bdpMap[std::string("leaf_spine_128_100G_OS2")] = 104000;  // RTT=8320
  topo2bdpMap[std::string("fat_k8_100G_OS2")] = 156000;      // RTT=12480 --> all 100G links
  topo2bdpMap[std::string("topology_40G_OS2")] = 153000; 
  topo2bdpMap[std::string("motivation_topology")] = 104000; 

  // topology_file
  bool found_topo2bdpMap = false;
  uint32_t irn_bdp_lookup = 0;
  for (auto pair : topo2bdpMap) {
      if (topology_file.find(pair.first) !=
          std::string::npos) {  // if topology file string includes the word
          irn_bdp_lookup = pair.second;
          found_topo2bdpMap = true;
          break;
      }
  }
  if (found_topo2bdpMap == false) {
      std::cout << __FILE__ << "(" << __LINE__ << ")"
                << " ERROR - topo2bdpMap has no matched item with " << topology_file << std::endl;
      assert(false);
  }

    // rdmaHw config
    for (uint32_t i = 0; i < node_num; i++) {
      if (n.Get(i)->GetNodeType() == 0) {  // is server
          // create RdmaHw
          Ptr<RdmaHw> rdmaHw = CreateObject<RdmaHw>();
          rdmaHw->SetAttribute("ClampTargetRate", BooleanValue(clamp_target_rate));
          rdmaHw->SetAttribute("AlphaResumInterval", DoubleValue(alpha_resume_interval));
          rdmaHw->SetAttribute("RPTimer", DoubleValue(rp_timer));
          rdmaHw->SetAttribute("FastRecoveryTimes", UintegerValue(fast_recovery_times));
          rdmaHw->SetAttribute("EwmaGain", DoubleValue(ewma_gain));
          rdmaHw->SetAttribute("RateAI", DataRateValue(DataRate(rate_ai)));
          rdmaHw->SetAttribute("RateHAI", DataRateValue(DataRate(rate_hai)));
          rdmaHw->SetAttribute("L2BackToZero", BooleanValue(l2_back_to_zero));
          rdmaHw->SetAttribute("L2ChunkSize", UintegerValue(l2_chunk_size));
          rdmaHw->SetAttribute("L2AckInterval", UintegerValue(l2_ack_interval));
          rdmaHw->SetAttribute("CcMode", UintegerValue(cc_mode));
          rdmaHw->SetAttribute("WMin", DoubleValue(w_min));
          rdmaHw->SetAttribute("WMax", DoubleValue(w_max));
          rdmaHw->SetAttribute("CNPGenerationInterval", UintegerValue(cnp_interval));
          rdmaHw->SetAttribute("RateDecreaseInterval", DoubleValue(rate_decrease_interval));
          rdmaHw->SetAttribute("MinRate", DataRateValue(DataRate(min_rate)));
          rdmaHw->SetAttribute("Mtu", UintegerValue(packet_payload_size));
          rdmaHw->SetAttribute("MiThresh", UintegerValue(mi_thresh));
          rdmaHw->SetAttribute("VarWin", BooleanValue(var_win));
          rdmaHw->SetAttribute("FastReact", BooleanValue(fast_react));
          rdmaHw->SetAttribute("MultiRate", BooleanValue(multi_rate));
          rdmaHw->SetAttribute("SampleFeedback", BooleanValue(sample_feedback));
          rdmaHw->SetAttribute("TargetUtil", DoubleValue(u_target));
          rdmaHw->SetAttribute("RateBound", BooleanValue(rate_bound));
          rdmaHw->SetAttribute("DctcpRateAI", DataRateValue(DataRate(dctcp_rate_ai)));
          rdmaHw->SetAttribute("IrnEnable", BooleanValue(enable_irn));
          // topo2bdpMap (e.g., longest BDP 25000: 8us * 25Gbps)
          rdmaHw->SetAttribute("IrnRtoHigh", TimeValue(MicroSeconds(320)));  // 1930
          rdmaHw->SetAttribute("IrnRtoLow", TimeValue(MicroSeconds(100)));   // 454
          rdmaHw->SetAttribute("IrnBdp", UintegerValue(irn_bdp_lookup));
          // Monitoring CNP Marking frequency of DCQCN
          if (cc_mode == 1) {
              Simulator::Schedule(NanoSeconds(cnp_mon_start), &cnp_freq_monitoring, cnp_output,
                                  rdmaHw);
          }

          // create and install RdmaDriver
          Ptr<RdmaDriver> rdma = CreateObject<RdmaDriver>();
          Ptr<Node> node = n.Get(i);
          rdma->SetNode(node);
          rdma->SetRdmaHw(rdmaHw);

          node->AggregateObject(rdma);
          rdma->Init();
          rdma->TraceConnectWithoutContext("QpComplete",
                                            MakeBoundCallback(qp_finish, fct_output));
          rdma->TraceConnectWithoutContext("QpStartTransmit",
                                            MakeCallback(qp_startTransmit));                                  
          rdma->TraceConnectWithoutContext("QpSemiComplete",
                                            MakeCallback(qp_semiComplete));                                  
      }
  }

    /**
   * @brief setup switch's CcMode and ACK with high priority
   */
  for (uint32_t i = 0; i < node_num; i++) {
    if (n.Get(i)->GetNodeType() == 1) {  // switch
        Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(n.Get(i));
        sw->SetAttribute("CcMode", UintegerValue(cc_mode));
        sw->SetAttribute("AckHighPrio", UintegerValue(1));
    }
  }

    /**
   * @brief setup routing
   */
  CalculateRoutes(n);
  SetRoutingEntries();

    /**
   * @brief get BDP and delay
   */
  maxRtt = maxBdp = 0;
  cout<<stderr<<" node_num="<< node_num<<endl;
  for (uint32_t i = 0; i < node_num; i++) {
      if (n.Get(i)->GetNodeType() != 0) continue;
      for (uint32_t j = i + 1; j < node_num; j++) {
          if (n.Get(j)->GetNodeType() != 0) continue;
          uint64_t delay = pairDelay[n.Get(i)][n.Get(j)];
          uint64_t txDelay = pairTxDelay[n.Get(i)][n.Get(j)];
          uint64_t rtt = delay * 2 + txDelay;
          uint64_t bw = pairBw[n.Get(i)][n.Get(j)];
          uint64_t bdp = rtt * bw / 1000000000 / 8;
          pairBdp[n.Get(i)][n.Get(j)] = bdp;
          pairBdp[n.Get(j)][n.Get(i)] = bdp;
          pairRtt[n.Get(i)][n.Get(j)] = rtt;
          pairRtt[n.Get(j)][n.Get(i)] = rtt;

          if (bdp > maxBdp) maxBdp = bdp;
          if (rtt > maxRtt) maxRtt = rtt;
      }
  }
  cout<<stderr<<","<<"maxRtt:"<< maxRtt<< " maxBdp: "<< maxBdp<<endl;
  assert(maxBdp == irn_bdp_lookup);

  std::cout << "Configuring switches" << std::endl;
  /* config ToR Switch */
  for (auto &pair : link_pairs) {
      Ptr<Node> probably_host = n.Get(pair.first);
      Ptr<Node> probably_switch = n.Get(pair.second);

      // host-switch link
      if (probably_host->GetNodeType() == 0 && probably_switch->GetNodeType() == 1) {
          Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(probably_switch);
          sw->m_isToR = true;
          uint32_t hostIP = serverAddress[pair.first].Get();
          sw->m_isToR_hostIP.insert(hostIP);
          if (idxNodeToR.find(sw->GetId()) == idxNodeToR.end()) {
              idxNodeToR[sw->GetId()] = sw;
          };
          //TOR SW集合
          if(torSwitchNodes.find(sw) == torSwitchNodes.end()){
            torSwitchNodes.insert(sw);
          }
      }
  }

  /* config load balancer's switches using ToR-to-ToR routing */
  if (lb_mode == 3 || lb_mode == 6 || lb_mode == 9 || lb_mode==0 || lb_mode==2) {  // Conga, Letflow, Conweave
    NS_LOG_INFO("Configuring Load Balancer's Switches");
    for (auto &pair : link_pairs) {
        Ptr<Node> probably_host = n.Get(pair.first);
        Ptr<Node> probably_switch = n.Get(pair.second);

        // host-switch link
        if (probably_host->GetNodeType() == 0 && probably_switch->GetNodeType() == 1) {
            Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(probably_switch);
            uint32_t hostIP = serverAddress[pair.first].Get();
            Settings::hostIp2SwitchId[hostIP] = sw->GetId();  // hostIP -> connected switch's ID
        }
    }

    
    // Conga: m_congaFromLeafTable, m_congaToLeafTable, m_congaRoutingTable
    // Letflow: m_letflowRoutingTable
    // Conweave: m_ConWeaveRoutingTable, m_rxToRId2BaseRTT
    for (auto i = nextHop.begin(); i != nextHop.end(); i++) {  // every node
        if (i->first->GetNodeType() == 1) {                    // switch
            Ptr<Node> nodeSrc = i->first;
            Ptr<SwitchNode> swSrc = DynamicCast<SwitchNode>(nodeSrc);  // switch
            uint32_t swSrcId = swSrc->GetId();

            if (swSrc->m_isToR) {
                // printf("--- ToR Switch %d\n", swSrcId);

                auto table1 = i->second;
                for (auto j = table1.begin(); j != table1.end(); j++) {
                    Ptr<Node> dst = j->first;  // dst
                    uint32_t dstIP = Settings::hostId2IpMap[dst->GetId()];
                    uint32_t swDstId = Settings::hostIp2SwitchId[dstIP];  // Rx(dst)ToR
                    
                    if (swSrcId == swDstId) {
                        continue;  // if in the same pod, then skip
                    }

                    if (lb_mode == 3) {
                        // initialize `m_congaFromLeafTable` and `m_congaToLeafTable`
                        swSrc->m_mmu->m_congaRouting
                            .m_congaFromLeafTable[swDstId];  // dynamically will be added in
                                                              // conga
                        swSrc->m_mmu->m_congaRouting.m_congaToLeafTable[swDstId];
                    }

                    // construct paths
                    uint32_t pathId;
                    uint8_t path_ports[4] = {0, 0, 0, 0};  // interface is always large than 0
                    vector<Ptr<Node>> nexts1 = j->second;
                    for (auto next1 : nexts1) {
                        uint32_t outPort1 = nbr2if[nodeSrc][next1].idx;
                        auto nexts2 = nextHop[next1][dst];
                        if (nexts2.size() == 1 && nexts2[0]->GetId() == swDstId) {
                            // this destination has 2-hop distance
                            uint32_t outPort2 = nbr2if[next1][nexts2[0]].idx;
                            // printf("[IntraPod-2hop] %d (%d)-> %d (%d) -> %d -> %d\n",
                            // nodeSrc->GetId(), outPort1, next1->GetId(), outPort2,
                            // nexts2[0]->GetId(), dst->GetId());
                            path_ports[0] = (uint8_t)outPort1;
                            path_ports[1] = (uint8_t)outPort2;
                            pathId = *((uint32_t *)path_ports);
                            pathHopMap[pathId] = 2;
                            assert(pathId < 10000);
                            // std::cout<<"pathId = "<<pathId<<"\n";
                            // std::cout<<std::to_string(swSrcId)+","+std::to_string(nexts1[0]->GetId())
                            // +","+std::to_string(nexts2[0]->GetId())+","+std::to_string(path_ports[0])
                            // +","+std::to_string(path_ports[1])<<"\n";
                            //存储路径
                            // assert(pathRouteMap.find(pathId)== pathRouteMap.end());
                            std::string pathRouteKey = getPahtRouteKey(swSrcId,swDstId,pathId);
                            pathRouteMap[pathRouteKey] = std::to_string(swSrcId)+",("+std::to_string(path_ports[0])
                                                +"),"+std::to_string(next1->GetId())+",("+std::to_string(path_ports[1])
                                                +"),"+std::to_string(nexts2[0]->GetId());
                            swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swDstId]
                                                .insert(pathId);
                            if (lb_mode == 2) {
                                swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swDstId]
                                    .insert(pathId);
                            }
                            if (lb_mode == 3) {
                                swSrc->m_mmu->m_congaRouting.m_congaRoutingTable[swDstId]
                                    .insert(pathId);
                            }
                            if (lb_mode == 6) {
                                swSrc->m_mmu->m_letflowRouting.m_letflowRoutingTable[swDstId]
                                    .insert(pathId);
                            }
                            if (lb_mode == 9) {
                                swSrc->m_mmu->m_conweaveRouting.m_ConWeaveRoutingTable[swDstId]
                                    .insert(pathId);
                                swSrc->m_mmu->m_conweaveRouting.m_rxToRId2BaseRTT[swDstId] =
                                    one_hop_delay * 4;
                            }
                            continue;
                        }

                        for (auto next2 : nexts2) {
                            uint32_t outPort2 = nbr2if[next1][next2].idx;
                            auto nexts3 = nextHop[next2][dst];
                            if (nexts3.size() == 1 && nexts3[0]->GetId() == swDstId) {
                                // this destination has 3-hop distance
                                uint32_t outPort3 = nbr2if[next2][nexts3[0]].idx;
                                // printf("[IntraPod-3hop] %d (%d)-> %d (%d) -> %d (%d) -> %d ->
                                // %d\n", nodeSrc->GetId(), outPort1, next1->GetId(), outPort2,
                                // next2->GetId(), outPort3, nexts3[0]->GetId(), dst->GetId());
                                path_ports[0] = (uint8_t)outPort1;
                                path_ports[1] = (uint8_t)outPort2;
                                path_ports[2] = (uint8_t)outPort3;
                                pathId = *((uint32_t *)path_ports);
                                pathHopMap[pathId] = 3;
                                assert(pathId < 10000);
                                //存储路径
                                std::string pathRouteKey = getPahtRouteKey(swSrcId,swDstId,pathId);
                                pathRouteMap[pathRouteKey] = std::to_string(swSrcId)+","+std::to_string(next1->GetId())
                                                        +","+std::to_string(next2->GetId())+
                                                        ","+std::to_string(nexts3[0]->GetId());
                                // if (lb_mode == 0|| lb_mode == 9) {
                                    swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swDstId]
                                        .insert(pathId);
                                // }
                                if (lb_mode == 2) {
                                    swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swDstId]
                                        .insert(pathId);
                                }
                                if (lb_mode == 3) {
                                    swSrc->m_mmu->m_congaRouting.m_congaRoutingTable[swDstId]
                                        .insert(pathId);
                                }
                                if (lb_mode == 6) {
                                    swSrc->m_mmu->m_letflowRouting
                                        .m_letflowRoutingTable[swDstId]
                                        .insert(pathId);
                                }
                                if (lb_mode == 9) {
                                    swSrc->m_mmu->m_conweaveRouting
                                        .m_ConWeaveRoutingTable[swDstId]
                                        .insert(pathId);
                                    swSrc->m_mmu->m_conweaveRouting.m_rxToRId2BaseRTT[swDstId] =
                                        one_hop_delay * 6;
                                }
                                continue;
                            }

                            for (auto next3 : nexts3) {
                                uint32_t outPort3 = nbr2if[next2][next3].idx;
                                auto nexts4 = nextHop[next3][dst];
                                if (nexts4.size() == 1 && nexts4[0]->GetId() == swDstId) {
                                    // this destination has 4-hop distance
                                    uint32_t outPort4 = nbr2if[next3][nexts4[0]].idx;
                                    // printf("[IntraPod-4hop] %d (%d)-> %d (%d) -> %d (%d) ->
                                    // %d (%d) -> %d -> %d\n", nodeSrc->GetId(), outPort1,
                                    // next1->GetId(), outPort2, next2->GetId(), outPort3,
                                    // next3->GetId(), outPort4, nexts4[0]->GetId(),
                                    // dst->GetId());
                                    path_ports[0] = (uint8_t)outPort1;
                                    path_ports[1] = (uint8_t)outPort2;
                                    path_ports[2] = (uint8_t)outPort3;
                                    path_ports[3] = (uint8_t)outPort4;
                                    pathHopMap[pathId] = 4;
                                    pathId = *((uint32_t *)path_ports);
                                    //存储路径
                                    assert(pathId < 10000);
                                    std::string pathRouteKey = getPahtRouteKey(swSrcId,swDstId,pathId);
                                    pathRouteMap[pathRouteKey] = std::to_string(swSrcId)+","+std::to_string(next1->GetId())
                                                        +","+std::to_string(next2->GetId())+
                                                        ","+std::to_string(next3->GetId());
                                                        +","+std::to_string(nexts4[0]->GetId());
                                    // if (lb_mode == 0|| lb_mode == 9) {
                                        swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swDstId]
                                            .insert(pathId);
                                    // }
                                    if (lb_mode == 2) {
                                        swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swDstId]
                                            .insert(pathId);
                                    }
                                    if (lb_mode == 3) {
                                        swSrc->m_mmu->m_congaRouting
                                            .m_congaRoutingTable[swDstId]
                                            .insert(pathId);
                                    }
                                    if (lb_mode == 6) {
                                        swSrc->m_mmu->m_letflowRouting
                                            .m_letflowRoutingTable[swDstId]
                                            .insert(pathId);
                                    }
                                    if (lb_mode == 9) {
                                        swSrc->m_mmu->m_conweaveRouting
                                            .m_ConWeaveRoutingTable[swDstId]
                                            .insert(pathId);
                                        swSrc->m_mmu->m_conweaveRouting
                                            .m_rxToRId2BaseRTT[swDstId] = one_hop_delay * 8;
                                    }
                                    continue;
                                } else {
                                    printf("Too large topology?\n");
                                    assert(false);
                                }
                            }
                        }
                    }
                    
                }
                //新增直连路径swSrc-swSrc, pathId = swSrcId
                assert(swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable.find(swSrcId) == swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable.end());
                uint8_t path_ports_self[4] = {(uint8_t)(swSrcId), 0, 0, 0};
                uint32_t pathId_self = *((uint32_t *)path_ports_self);
                pathHopMap[pathId_self] = 0;
                swSrc->m_mmu->m_ecmpRouting.m_ecmpRoutingTable[swSrcId]
                .insert(pathId_self);
                std::string pathRouteKey = getPahtRouteKey(swSrcId,swSrcId,pathId_self);
                pathRouteMap[pathRouteKey] = std::to_string(swSrcId);
            }
        }
    }

    for(auto pair: pathRouteMap){
        std::cout<<"pathRouteMap : \n";
        std::cout<<pair.first<<" : "<< pair.second<<"\n";
    }
    // m_outPort2BitRateMap - only for Conga
    for (auto i = nextHop.begin(); i != nextHop.end(); i++) {  // every node
        if (i->first->GetNodeType() == 1) {                    // switch
            Ptr<Node> node = i->first;
            Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(node);  // switch
            uint32_t swId = sw->GetId();

            auto table = i->second;
            for (auto j = table.begin(); j != table.end(); j++) {
                Ptr<Node> dst = j->first;  // dst
                uint32_t dstIP = Settings::hostId2IpMap[dst->GetId()];
                uint32_t swDstId = Settings::hostIp2SwitchId[dstIP];

                for (auto next : j->second) {
                    uint32_t outPort = nbr2if[node][next].idx;
                    uint64_t bw = nbr2if[node][next].bw;
                    sw->m_mmu->m_congaRouting.SetLinkCapacity(outPort, bw);
                    // printf("Node: %d, interface: %d, bw: %lu\n", swId, outPort, bw);
                }
            }
        }
    }

    // Constant setup, and switchInfo
    for (auto i = nextHop.begin(); i != nextHop.end(); i++) {  // every node
        if (i->first->GetNodeType() == 1) {
            Ptr<Node> node = i->first;
            Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(node);  // switch
            NS_LOG_INFO("Switch Info - ID:%u, ToR:%d\n" % (sw->GetId(), sw->m_isToR));
            // if (lb_mode == 0 || lb_mode == 9) {
                sw->m_mmu->m_ecmpRouting.SetSwitchInfo(sw->m_isToR, sw->GetId());
            // }
            if (lb_mode == 2) {
                sw->m_mmu->m_ecmpRouting.SetSwitchInfo(sw->m_isToR, sw->GetId());
            }
            if (lb_mode == 3) {
                sw->m_mmu->m_congaRouting.SetConstants(conga_dreTime, conga_agingTime,
                                                        conga_flowletTimeout, conga_quantizeBit,
                                                        conga_alpha);
                sw->m_mmu->m_congaRouting.SetSwitchInfo(sw->m_isToR, sw->GetId());
            }
            if (lb_mode == 6) {
                sw->m_mmu->m_letflowRouting.SetConstants(letflow_agingTime,
                                                          letflow_flowletTimeout);
                sw->m_mmu->m_letflowRouting.SetSwitchInfo(sw->m_isToR, sw->GetId());
            }
            if (lb_mode == 9) {
                sw->m_mmu->m_conweaveRouting.SetConstants(
                    conweave_extraReplyDeadline, conweave_extraVOQFlushTime,
                    conweave_txExpiryTime, conweave_defaultVOQWaitingTime,
                    conweave_pathPauseTime, conweave_pathAwareRerouting);
                sw->m_mmu->m_conweaveRouting.SetSwitchInfo(sw->m_isToR, sw->GetId());
            }
        }
    }

    // schedule conga timeout monitor
    if (lb_mode == 3) {  // CONGA
        Simulator::Schedule(Seconds(flowgen_stop_time + simulator_extra_time),
                            conga_history_print);
    }
    if (lb_mode == 6) {  // LETFLOW
        Simulator::Schedule(Seconds(flowgen_stop_time + simulator_extra_time),
                            letflow_history_print);
    }
    if (lb_mode == 9) {  // CONWEAVE
        Simulator::Schedule(Seconds(flowgen_stop_time + simulator_extra_time),
                            conweave_history_print);
    }

  }
  // populate routing tables (although we use our custom impl in switch_node.cc)
  Ipv4GlobalRoutingHelper::PopulateRoutingTables();    // maintain port number for each host
  
  for (uint32_t i = 0; i < node_num; i++) {
    if (n.Get(i)->GetNodeType() == 0) {
        portNumber[i] = 30000;  // each host use port number from 10000
        dportNumber[i] = 10000;
    }
  }


  //输入
  if (flow_num > 0) {
    // ReadFlowInput();
    ScheduleFlowInputs();
  }

  //调度算法
  uint32_t Capacity = 10, roundMax = 15;
  schedule_output = fopen(schedule_output_file.c_str(), "w");  
  queueLen_output = fopen(queueLen_output_file.c_str(), "w");  
//   Ptr<UtilityFunction> uf = CreateObject<UtilityFunction>(0.2,log(19));
  Ptr<UtilityFunction> uf = CreateObject<UtilityFunction>(-0.1);
  std::vector<Ptr<NetworkPath>> pathList;
    Ptr<NetworkMonitor> network = CreateObject<NetworkMonitor>();
    //更新路径信息
    // std::vector<Ptr<NetworkPath>> pathList;
    for(auto srcTor : torSwitchNodes){
        for(auto dstTor : torSwitchNodes){
            // if(srcTor==dstTor){
            //     continue;
            // }
            std::map<uint32_t, std::set<uint32_t> > RoutingTable = srcTor->m_mmu->m_ecmpRouting.m_ecmpRoutingTable;
            std::set<uint32_t> pathIds= RoutingTable[dstTor->GetId()];

            for(auto pathId : pathIds)//起始地到目的地的路径列表
            {
                Ptr<NetworkPath> networkPath = CreateObject<NetworkPath>();
                networkPath->id = pathId;
                networkPath->src = srcTor->GetId();
                networkPath->dst = dstTor->GetId();
                networkPath->hopNum = pathHopMap[pathId];
                networkPath->delay = one_hop_delay;
                std::string pathRouteKey = getPahtRouteKey(srcTor->GetId(),dstTor->GetId(),pathId);
                networkPath->route = pathRouteMap[pathRouteKey];
                // networkPath->velocity = finalBW;
                pathList.push_back(networkPath);
            }
        }
    }

    // for (uint32_t i = 0; i < n.GetN(); i++){
    //     Ptr<Node> srcServerNode = n.Get(i);
    //     if(srcServerNode->GetNodeType()==0){
    //         continue;
    //     }
    //     for(uint32_t j = 0; j < n.GetN(); j++){
    //         if(i==j){
    //             continue;
    //         }
    //         Ptr<Node> dstServerNode = n.Get(j);
    //         if(dstServerNode->GetNodeType()==0){
    //             continue;
    //         }
    //         uint32_t srcAddress = serverAddress[srcServerNode->GetId()].Get();
    //         uint32_t srcTorId = Settings::hostIp2SwitchId[srcAddress];
    //         Ptr<Node> srcTorNode = n.Get(srcTorId);
    //         Ptr<SwitchNode> srcTor = DynamicCast<SwitchNode>(srcTorNode);  // switch
    //         std::map<uint32_t, std::set<uint32_t> > RoutingTable = srcTor->m_mmu->m_ecmpRouting.m_ecmpRoutingTable;
        
    //         uint32_t dstAddress = serverAddress[dstServerNode->GetId()].Get();
    //         uint32_t dstTorId = Settings::hostIp2SwitchId[dstAddress];
    //         Ptr<Node> dstTorNode = n.Get(dstTorId);
    //         Ptr<SwitchNode> dstTor = DynamicCast<SwitchNode>(dstTorNode);  // switch
    //         std::set<uint32_t> pathIds= RoutingTable[dstTorId];
    //         for(auto pathId : pathIds)//起始地到目的地的路径列表
    //         {
    //             Ptr<NetworkPath> networkPath = CreateObject<NetworkPath>();
    //             // std::vector<double> bwVec;
    //             // uint32_t hostId = srcServerNode->GetId();
    //             // Ptr<SwitchNode> curNode = srcTor;
    //             // uint32_t pktType = 1;//数据报
    //             // double hostTorRate = DynamicCast<QbbNetDevice>(srcServerNode->GetDevice(1))->GetDataRate().GetBitRate();
    //             // bwVec.push_back(hostTorRate);
    //             //计算该条路径的等效带宽
    //             // double finalBW = bwVec[std::min_element(bwVec.begin(),bwVec.end()) - bwVec.begin()];
    //             // std::string pathKey = networkMonitor->getPathKey(i,j);
    //             // Ptr<NetworkPath> networkPath = (networkMonitor->pathMap[pathKey])[pathId];
    //             networkPath->id = pathId;
    //             networkPath->src = i;
    //             networkPath->dst = j;
    //             // networkPath->velocity = finalBW;
    //             pathList.push_back(networkPath);
    //         }
    //     }

    // }
    network->pathList = pathList;
    network->pathNum = pathList.size();
    network->convertToMap();
    for (uint32_t i = 0; i < Settings::node_num; i++) {
        if (n.Get(i)->GetNodeType() == 0) {  // is server
            Ptr<ScheduleRDMA> scheduleRDMA = CreateObject<ScheduleRDMA>();
            scheduleRDMA->Init(wqeMap[i],network,uf,roundMax,Capacity);
            Ptr<Node> server = n.Get(i);
            Ptr<RdmaDriver> rdmaDriver = server->GetObject<RdmaDriver>();
            Ptr<RdmaHw> rdmaHw = rdmaDriver->m_rdma;
            scheduleRDMA->node = server;
            scheduleRDMA->nodeMap = nodeMap;
            scheduleRDMA->schedulePolicy = schedule_mode;
            server->AggregateObject(scheduleRDMA);
            // rdmaHw->scheduleRDMA = scheduleRDMA;
            if(scheduleRDMA->WQEs.size()>0 || scheduleRDMA->arrivedWQEs.size()>0){
                // Simulator::Schedule(Seconds(2 + (i) * 0.00000001), &ScheduleSimulator,scheduleRDMA);
                Simulator::Schedule(Seconds(2), &ScheduleSimulator,scheduleRDMA);
            }
        }  
    }
  
  
//   std::vector<Ptr<WQE>> finishedWQEs = scheduleRDMA->schedule();
  //数据流生成
//   flow_num = finishedWQEs.size();
//   if (flow_num > 0) {
//     // generate flows
//     Simulator::Schedule(Seconds(0), &ScheduleFlowInputs, finishedWQEs);
    
//   }
  //模拟仿真
  
  // schedule link down
  if (link_down_time > 0) {
    Simulator::Schedule(Seconds(flowgen_start_time) + MicroSeconds(link_down_time),
                        &TakeDownLink, n, n.Get(link_down_A), n.Get(link_down_B));
  }

  if (lb_mode == 9) {
    voq_output = fopen(voq_mon_file.c_str(), "w");                // specific to ConWeave
    voq_detail_output = fopen(voq_mon_detail_file.c_str(), "w");  // specific to ConWeave
  }
  uplink_output = fopen(uplink_mon_file.c_str(), "w");  // common
  conn_output = fopen(conn_mon_file.c_str(), "w");      // common
  // update torId2UplinkIf, torId2DownlinkIf
  for (size_t ToRId = 0; ToRId < Settings::node_num; ToRId++) {
    Ptr<Node> node = n.Get(ToRId);
    if (node->GetNodeType() == 1) {  // switches
        auto swNode = DynamicCast<SwitchNode>(n.Get(ToRId));
        if (swNode->m_isToR) {  // TOR switch
            for (auto &nextNodeIf : nbr2if[node]) {
                if (nextNodeIf.first->GetNodeType() ==
                    1) {  // nextNode is switch (i.e., uplink)
                    auto &vec = torId2UplinkIf[ToRId];
                    vec.push_back(
                        nextNodeIf.second.idx);  // record this uplink port (outDev index)
                    // printf("Sw %lu - uplink port %u\n", ToRId, nextNodeIf.second.idx);  //
                    // debugging
                } else {
                    auto &vec = torId2DownlinkIf[ToRId];
                    vec.push_back(
                        nextNodeIf.second.idx);  // record this downlink port (outDev index)
                    // printf("Sw %lu - downlink port %u\n", ToRId, nextNodeIf.second.idx);  //
                    // debugging
                }
            }
        }
    }
  }

  Simulator::Schedule(Seconds(flowgen_start_time), &periodic_monitoring, voq_output,
  voq_detail_output, uplink_output, conn_output, &lb_mode);

//   Simulator::Schedule(Seconds(flowgen_start_time), &queueLen_monitoring, queueLen_output);

//   wqe_output = fopen("/home/seu/repos/ns-3/ns-allinone-3.19/ns-3.19/mix/output/123/123_wqe_res.txt", "w");
    wqe_output = fopen(wqe_output_file.c_str(), "w");  
    fprintf(wqe_output, "id  size src dst arrivalTime deadline weight startTime completionTime realStartTime realSemiCompletionTime realFullCompletionTime obj accuracy\n");
      //
    // Now, do the actual simulation.
    //
    std::cout << "------------------------------------------" << std::endl;
    std::cout << "Running Simulation.\n";
    fflush(stdout);
    NS_LOG_INFO("Run Simulation.");
    Simulator::Schedule(Seconds(flowgen_start_time),
                        &stop_simulation_middle);  // check every 100us
    Simulator::Stop(Seconds(flowgen_stop_time + 10.0));
    Simulator::Run();

    /*-----------------------------------------------------------------------------*/
    /*----- we don't need below. Just we can enforce to close this simulation. -----*/
    /*-----------------------------------------------------------------------------*/
    for (uint32_t i = 0; i < node_num; i++) {
        if (n.Get(i)->GetNodeType() == 1) continue;
        Ptr<Node> node = n.Get(i);
        Ptr<ScheduleRDMA> scheduleRDMA = node->GetObject<ScheduleRDMA>();
        std::cerr<<"node "<<i<<" WQE : unarrived = "<<scheduleRDMA->WQEs.size()
        <<" arrived = "<< scheduleRDMA->arrivedWQEs.size()<< " scheduled = "<<scheduleRDMA->finishedWQEs.size()<<"\n";
        // Ptr<SwitchNode> sw = DynamicCast<SwitchNode>(n.Get(i));
        // std::cerr<<"node "<<sw->GetId();
        // sw->PrintTorTable();
        // sw->PrintPktTable();
    }
    Simulator::Destroy();
    NS_LOG_INFO("Total number of packets: " << RdmaHw::nAllPkts);
    NS_LOG_INFO("Done.");
    endt = clock();
    std::cerr << (double)(endt - begint) / CLOCKS_PER_SEC << "\n";
}


