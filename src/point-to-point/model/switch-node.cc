#include "switch-node.h"

#include "assert.h"
#include "ns3/boolean.h"
#include "ns3/conweave-routing.h"
#include "ns3/double.h"
#include "ns3/flow-id-tag.h"
#include "ns3/int-header.h"
#include "ns3/ipv4-header.h"
#include "ns3/ipv4.h"
#include "ns3/letflow-routing.h"
#include "ns3/packet.h"
#include "ns3/pause-header.h"
#include "ns3/settings.h"
#include "ns3/uinteger.h"
#include "ppp-header.h"
#include "qbb-net-device.h"

namespace ns3 {

TypeId SwitchNode::GetTypeId(void) {
    static TypeId tid =
        TypeId("ns3::SwitchNode")
            .SetParent<Node>()
            .AddConstructor<SwitchNode>()
            .AddAttribute("EcnEnabled", "Enable ECN marking.", BooleanValue(false),
                          MakeBooleanAccessor(&SwitchNode::m_ecnEnabled), MakeBooleanChecker())
            .AddAttribute("CcMode", "CC mode.", UintegerValue(0),
                          MakeUintegerAccessor(&SwitchNode::m_ccMode),
                          MakeUintegerChecker<uint32_t>())
            .AddAttribute("AckHighPrio", "Set high priority for ACK/NACK or not", UintegerValue(0),
                          MakeUintegerAccessor(&SwitchNode::m_ackHighPrio),
                          MakeUintegerChecker<uint32_t>());
    return tid;
}

SwitchNode::SwitchNode() {
    m_ecmpSeed = m_id;
    m_isToR = false;
    m_node_type = 1;
    m_isToR = false;
    m_drill_candidate = 2;
    m_mmu = CreateObject<SwitchMmu>();
    // Conga's Callback for switch functions
    m_mmu->m_congaRouting.SetSwitchSendCallback(MakeCallback(&SwitchNode::DoSwitchSend, this));
    m_mmu->m_congaRouting.SetSwitchSendToDevCallback(
        MakeCallback(&SwitchNode::SendToDevContinue, this));
    // ConWeave's Callback for switch functions
    m_mmu->m_conweaveRouting.SetSwitchSendCallback(MakeCallback(&SwitchNode::DoSwitchSend, this));
    m_mmu->m_conweaveRouting.SetSwitchSendToDevCallback(
        MakeCallback(&SwitchNode::SendToDevContinue, this));

    // ECMP's Callback for switch functions
    m_mmu->m_ecmpRouting.SetSwitchSendCallback(MakeCallback(&SwitchNode::DoSwitchSend, this));
    m_mmu->m_ecmpRouting.SetSwitchSendToDevCallback(
        MakeCallback(&SwitchNode::SendToDevContinue, this));

    for (uint32_t i = 0; i < pCnt; i++) {
        m_txBytes[i] = 0;
    }
}

/**
 * @brief Load Balancing
 */
uint32_t SwitchNode::DoLbFlowECMP(Ptr<const Packet> p, const CustomHeader &ch,
                                  const std::vector<int> &nexthops) {
    // pick one next hop based on hash
    union {
        uint8_t u8[4 + 4 + 2 + 2];
        uint32_t u32[3];
    } buf;
    buf.u32[0] = ch.sip;
    buf.u32[1] = ch.dip;
    if (ch.l3Prot == 0x6)
        buf.u32[2] = ch.tcp.sport | ((uint32_t)ch.tcp.dport << 16);
    else if (ch.l3Prot == 0x11)  // XXX RDMA traffic on UDP
        buf.u32[2] = ch.udp.sport | ((uint32_t)ch.udp.dport << 16);
    else if (ch.l3Prot == 0xFC || ch.l3Prot == 0xFD)  // ACK or NACK
        buf.u32[2] = ch.ack.sport | ((uint32_t)ch.ack.dport << 16);
    else if (ch.l3Prot == 0xFF)  // CNP
        buf.u32[2] = ch.cnp.sport | ((uint32_t)ch.cnp.dport << 16);
    else {
        std::cout << "[ERROR] Sw(" << m_id << ")," << PARSE_FIVE_TUPLE(ch)
                  << "Cannot support other protoocls than TCP/UDP (l3Prot:" << ch.l3Prot << ")"
                  << std::endl;
        assert(false && "Cannot support other protoocls than TCP/UDP");
    }

    uint32_t hashVal = EcmpHash(buf.u8, 12, m_ecmpSeed);
    uint32_t idx = hashVal % nexthops.size();
    return nexthops[idx];
}

/*-----------------CONGA-----------------*/
uint32_t SwitchNode::DoLbConga(Ptr<Packet> p, CustomHeader &ch, const std::vector<int> &nexthops) {
    return DoLbFlowECMP(p, ch, nexthops);  // flow ECMP (dummy)
}

/*-----------------Letflow-----------------*/
uint32_t SwitchNode::DoLbLetflow(Ptr<Packet> p, CustomHeader &ch,
                                 const std::vector<int> &nexthops) {
    if (m_isToR && nexthops.size() == 1) {
        if (m_isToR_hostIP.find(ch.sip) != m_isToR_hostIP.end() &&
            m_isToR_hostIP.find(ch.dip) != m_isToR_hostIP.end()) {
            return nexthops[0];  // intra-pod traffic
        }
    }

    /* ONLY called for inter-Pod traffic */
    uint32_t outPort = m_mmu->m_letflowRouting.RouteInput(p, ch);
    if (outPort == LETFLOW_NULL) {
        assert(nexthops.size() == 1);  // Receiver's TOR has only one interface to receiver-server
        outPort = nexthops[0];         // has only one option
    }
    assert(std::find(nexthops.begin(), nexthops.end(), outPort) !=
           nexthops.end());  // Result of Letflow cannot be found in nexthops
    return outPort;
}

/*-----------------DRILL-----------------*/
uint32_t SwitchNode::CalculateInterfaceLoad(uint32_t interface) {
    Ptr<QbbNetDevice> device = DynamicCast<QbbNetDevice>(m_devices[interface]);
    NS_ASSERT_MSG(!!device && !!device->GetQueue(),
                  "Error of getting a egress queue for calculating interface load");
    return device->GetQueue()->GetNBytesTotal();  // also used in HPCC
}

uint32_t SwitchNode::DoLbDrill(Ptr<const Packet> p, const CustomHeader &ch,
                               const std::vector<int> &nexthops) {
    // find the Egress (output) link with the smallest local Egress Queue length
    uint32_t leastLoadInterface = 0;
    uint32_t leastLoad = std::numeric_limits<uint32_t>::max();
    auto rand_nexthops = nexthops;
    std::random_shuffle(rand_nexthops.begin(), rand_nexthops.end());

    std::map<uint32_t, uint32_t>::iterator itr = m_previousBestInterfaceMap.find(ch.dip);
    if (itr != m_previousBestInterfaceMap.end()) {
        leastLoadInterface = itr->second;
        leastLoad = CalculateInterfaceLoad(itr->second);
    }

    uint32_t sampleNum =
        m_drill_candidate < rand_nexthops.size() ? m_drill_candidate : rand_nexthops.size();
    for (uint32_t samplePort = 0; samplePort < sampleNum; samplePort++) {
        uint32_t sampleLoad = CalculateInterfaceLoad(rand_nexthops[samplePort]);
        if (sampleLoad < leastLoad) {
            leastLoad = sampleLoad;
            leastLoadInterface = rand_nexthops[samplePort];
        }
    }
    m_previousBestInterfaceMap[ch.dip] = leastLoadInterface;
    return leastLoadInterface;
}

/*------------------ConWeave Dummy ----------------*/
uint32_t SwitchNode::DoLbConWeave(Ptr<const Packet> p, const CustomHeader &ch,
                                  const std::vector<int> &nexthops) {
    return DoLbFlowECMP(p, ch, nexthops);  // flow ECMP (dummy)
}
/*----------------------------------*/

void SwitchNode::CheckAndSendPfc(uint32_t inDev, uint32_t qIndex) {
    Ptr<QbbNetDevice> device = DynamicCast<QbbNetDevice>(m_devices[inDev]);
    bool pClasses[qCnt] = {0};
    m_mmu->GetPauseClasses(inDev, qIndex, pClasses);
    for (int j = 0; j < qCnt; j++) {
        if (pClasses[j]) {
            uint32_t paused_time = device->SendPfc(j, 0);
            m_mmu->SetPause(inDev, j, paused_time);
            m_mmu->m_pause_remote[inDev][j] = true;
            /** PAUSE SEND COUNT ++ */
        }
    }

    for (int j = 0; j < qCnt; j++) {
        if (!m_mmu->m_pause_remote[inDev][j]) continue;

        if (m_mmu->GetResumeClasses(inDev, j)) {
            device->SendPfc(j, 1);
            m_mmu->SetResume(inDev, j);
            m_mmu->m_pause_remote[inDev][j] = false;
        }
    }
}
void SwitchNode::CheckAndSendResume(uint32_t inDev, uint32_t qIndex) {
    Ptr<QbbNetDevice> device = DynamicCast<QbbNetDevice>(m_devices[inDev]);
    if (m_mmu->GetResumeClasses(inDev, qIndex)) {
        device->SendPfc(qIndex, 1);
        m_mmu->SetResume(inDev, qIndex);
    }
}

void SwitchNode::UpdateTorTable(uint32_t hostNodeId, uint32_t flow_id, uint32_t ts, uint32_t pktSize, uint32_t queueLen, uint32_t inDev) {
    FlowPacketStampTime flowPacketStampTime;
    flowPacketStampTime.flow_id = flow_id;
    flowPacketStampTime.totalPktSize = pktSize;
    flowPacketStampTime.updateTime = Simulator::Now().GetNanoSeconds();
    auto it = m_torTable.find(hostNodeId);
    if( it == m_torTable.end()){
        TorTable TorTable;
        flowPacketStampTime.beginTimeStamp =  ts;
        flowPacketStampTime.endTimeStamp = ts;
        flowPacketStampTime.realBW = UINT32_MAX;
        TorTable.insertOrUpdate(flowPacketStampTime);
        TorTable.setQueueLen(queueLen);
        TorTable.setInDev(inDev);
        m_torTable.insert(std::make_pair(hostNodeId, TorTable));
    }else{
        // 外层存在 hostNodeId：直接操作内层 map 的引用
        auto& torTable = it->second; // 使用引用避免拷贝
        flowPacketStampTime.beginTimeStamp = ts;
        flowPacketStampTime.endTimeStamp = ts;
        flowPacketStampTime.realBW = UINT32_MAX;
        torTable.insertOrUpdate(flowPacketStampTime);
        torTable.setQueueLen(queueLen);
    }

    // FlowPacketStampTime flowPacketStampTime;
    // flowPacketStampTime.flowKey = flowKey;
    // flowPacketStampTime.totalPktSize = pktSize;
    // flowPacketStampTime.updateTime = Simulator::Now().GetNanoSeconds();
    // auto it = m_torTable.find(hostNodeId);
    // if( it == m_torTable.end()){
    //     std::map<std::string,FlowPacketStampTime> map;
    //     flowPacketStampTime.beginTimeStamp =  ts;
    //     flowPacketStampTime.endTimeStamp = ts;
    //     flowPacketStampTime.realBW = UINT32_MAX;
    //     // map.insert(std::make_pair(flowKey, flowPacketStampTime));
    //     map[flowKey] = flowPacketStampTime;
    //     m_torTable.insert(std::make_pair(hostNodeId, map));
    // }else{
    //     // 外层存在 hostNodeId：直接操作内层 map 的引用
    //     auto& innerMap = it->second; // 使用引用避免拷贝
    //     auto itt = innerMap.find(flowKey);
    //     if (itt == innerMap.end()) {
    //         // 内层不存在 flowKey：插入新值
    //         flowPacketStampTime.beginTimeStamp = ts;
    //         flowPacketStampTime.endTimeStamp = ts;
    //         flowPacketStampTime.realBW = UINT32_MAX;
    //         innerMap.insert({flowKey, flowPacketStampTime}); // 使用 insert
    //     } else {
    //         // 内层存在 flowKey：直接修改原对象
    //         FlowPacketStampTime& existing = itt->second;
    //         existing.endTimeStamp = ts;
    //         existing.totalPktSize += pktSize;
    //         uint32_t time_interval = ts - existing.beginTimeStamp;
    //         if (time_interval > 0) {
    //             existing.realBW = static_cast<double>(existing.totalPktSize)*8  /time_interval; //bit/ns
    //         }            
    //         existing.updateTime = Simulator::Now().GetNanoSeconds();
    //     }
    // }
}

void SwitchNode::UpdatePktTable(uint32_t pktType, std::uint32_t enqueueTime, uint32_t dequeueTime, uint32_t pktSize, uint32_t queueLen, uint32_t totalQueueLen){
    FlowPacketStampTime flowPacketStampTime;
    flowPacketStampTime.flow_id = pktType;
    flowPacketStampTime.totalPktSize = pktSize;
    flowPacketStampTime.beginTimeStamp = enqueueTime;
    flowPacketStampTime.endTimeStamp = dequeueTime;
    flowPacketStampTime.queueLen = queueLen ;
    // if(this->m_id == 133){
        // std::cout<<"123\n";
    // }
    if(dequeueTime == enqueueTime){
        //没有延迟，认为这段速率无限大
        flowPacketStampTime.realBW = UINT32_MAX;
    }else{
        //bit / ns
        flowPacketStampTime.realBW = double(flowPacketStampTime.totalPktSize) * 8/double(dequeueTime - enqueueTime);
    }
    flowPacketStampTime.updateTime = Simulator::Now().GetNanoSeconds();
    auto it = m_pktTable.find(pktType);
    // Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(m_devices[pktType]);
    // uint32_t linkRate = dev->GetDataRate().GetBitRate()/ 1000000000;
    uint32_t linkRate = 100;
    if( it == m_pktTable.end()){
        // std::vector<FlowPacketStampTime> vec ;
        // vec.push_back(flowPacketStampTime);
        // m_pktTable.insert(std::make_pair(pktType, vec));
        PktTable pktTable ;
        pktTable.insert(flowPacketStampTime);
        m_pktTable.insert(std::make_pair(pktType, pktTable));
        if(pktType!=0){
            pktTable.updateAve(enqueueTime,dequeueTime,pktSize,linkRate,queueLen,totalQueueLen);
        }
    }else{
        // 外层存在 pktType：直接操作内层 map 的引用
        // auto& vec = it->second; // 使用引用避免拷贝-
        // vec.push_back(flowPacketStampTime);
        auto& pktTable = it->second; // 使用引用避免拷贝-
        pktTable.insert(flowPacketStampTime);
        if(pktType!=0){
            pktTable.updateAve(enqueueTime,dequeueTime,pktSize,linkRate,queueLen,totalQueueLen);
        }

    }
    
}

void PktTable::updateAve(uint32_t enqueueTime, uint32_t dequeueTime, uint32_t pktSize, uint32_t linkRate, uint32_t queueLen, uint32_t totalQueueLen){
    if(count_latency == 0){
        ave_tp = linkRate;
        begin_tp = dequeueTime;
        end_tp = dequeueTime;
        totalPktSize  = pktSize;
        ave_latency = dequeueTime - enqueueTime;
    }else{
        // ave_tp = (ave_tp * ((end_tp - begin_tp)/(dequeueTime - begin_tp)) + pktSize * 8.0/(dequeueTime - begin_tp));
        totalPktSize +=pktSize;
        // ave_tp = 0.9 * ave_tp + 0.1 * (dequeueTime == end_tp? linkRate : pktSize*8/double(dequeueTime - end_tp));
        // ave_latency = ceil(0.9 * ave_latency *(1.0-1.0/(count_latency+1.0)) 
                            // + 0.1 * (dequeueTime - enqueueTime) /(count_latency+1.0) );
        // ave_latency = ceil(0.9 * ave_latency + 0.1 * (dequeueTime - enqueueTime)  );
        // ave_latency = ceil(ave_latency * (1.0-1.0/(count_latency+1.0)) + double(dequeueTime - enqueueTime)/(count_latency+1));
        ave_latency = ceil(queueLen*8.0/linkRate);
    }
    count_latency++;
    end_tp = dequeueTime;
    count_latency ++;
    // queueLen = queueLen;
    // totalQueueLen = totalQueueLen;
    setQueueLen(queueLen);
    setTotalQueueLen(totalQueueLen);
}
// 打印 m_torTable 的内容
// void SwitchNode::PrintTorTable() const {
//     std::cerr<<"===== ToR Table Content =====\n";
//     for (const auto& torEntry : m_torTable) {
//         uint32_t hostNodeId = torEntry.first;
//         std::cerr<<"Host Node ID: " << hostNodeId<<"\n";
        
//         for (const auto& flowEntry : torEntry.second) {
//             const std::string& flowKey = flowEntry.first;
//             const FlowPacketStampTime& stamp = flowEntry.second;
            
//             std::cerr<<"  ├─ Flow Key: " << flowKey<<"\n";
//             std::cerr<<"  │  ├─ Begin Time: " << stamp.beginTimeStamp << " ns\n";
//             std::cerr<<"  │  ├─ End Time: " << stamp.endTimeStamp << " ns\n";
//             std::cerr<<"  │  ├─ Time Gap: " << stamp.endTimeStamp - stamp.beginTimeStamp<< " ns\n";
//             std::cerr<<"  │  ├─ Total Size: " << stamp.totalPktSize << " bytes\n";
//             std::cerr<<"  │  ├─ Real BW: " << stamp.realBW << " bit / ns\n";
//             std::cerr<<"  │  └─ Update Time: " << stamp.updateTime << " ns\n";
//         }
//     }
// }

// 打印 m_pktTable 的内容
// void SwitchNode::PrintPktTable() const {
//     std::cerr<<"===== Packet Table Content =====\n";
//     for (const auto& pktEntry : m_pktTable) {
//         uint32_t pktTypeId = pktEntry.first;
//         std::cerr<<"Packet Type ID: " << pktTypeId<<"\n";
        
//         for (const auto& stamp : pktEntry.second) {
//             std::cerr<<"  ├─ pktType: " << stamp.flowKey<<"\n";
//             std::cerr<<"  │  ├─ Begin Time: " << stamp.beginTimeStamp << " ns\n";
//             std::cerr<<"  │  ├─ End Time: " << stamp.endTimeStamp << " ns\n";
//             std::cerr<<"  │  ├─ Total Size: " << stamp.totalPktSize << " bytes\n";
//             std::cerr<<"  │  ├─ Real BW: " << stamp.realBW << " bit / ns\n";
//             std::cerr<<"  │  └─ Update Time: " << stamp.updateTime << " ns\n";
//         }
//     }
// }

double TorTable::getHistoryBW(uint32_t minTime, uint32_t pktSize) {
    uint32_t index = pktSize/1000;
    while(index>0 && pktSizeMap.find(index)==pktSizeMap.end()){
        index--;
    }
    if(pktSizeMap.find(index)==pktSizeMap.end()){
       return -1;
    }else{
        return pktSizeMap.find(index)->second;
    }
}


double TorTable::getRealBW(uint32_t minTime, uint32_t pktSize) {
    double totalSize = 0.0;
    uint32_t totalInterval = 0;
    // for (const auto& pair : torTimeOrderMap) {
    //     auto time = pair.first;
    //     auto packet = pair.second;
    //     (Simulator::Now().GetTimeStep() - time) 
    //     // if(time < Simulator::Now().GetTimeStep()-2200){
    //         // return UINT32_MAX;
    //     // }
        
    //     // break;
    //     // std::cout << "updateTime: " << time 
    //     //           << ", FlowKey: " << packet.flowKey << "\n";
    //     // if(time<minTime){
    //     //     break;
    //     // }
    //     totalSize+=packet.totalPktSize;
    //     totalInterval += (packet.endTimeStamp - packet.beginTimeStamp);
    //     if(totalSize>pktSize){
    //         break;
    //     }
    // }
    uint32_t index = pktSize/1000;
    while(index>0 && pktSizeMap.find(index)==pktSizeMap.end()){
        index--;
    }
    if(pktSizeMap.find(index)==pktSizeMap.end() || index <=2){
        for (const auto& pair : torTimeOrderMap) {
            auto time = pair.first;
            auto packet = pair.second;
            // std::cout << "updateTime: " << time 
            //           << ", FlowKey: " << packet.flowKey << "\n";
            // if(time<minTime){
            //     break;
            // }
            totalSize+=packet.totalPktSize;
            totalInterval += (packet.endTimeStamp - packet.beginTimeStamp);
            if(time<minTime){
                break;
            }
        }
    }else{
        return pktSizeMap.find(index)->second;
    }
    double realBW = totalInterval==0?UINT32_MAX:totalSize * 8/totalInterval; //bit/ns
    return realBW;
}

double SwitchNode::GetTorRate(uint32_t hostId, uint32_t pktSize)
{
    auto it = m_torTable.find(hostId);
    if( it != m_torTable.end()){
        // 外层存在 hostNodeId：直接操作内层 map 的引用
        auto& torTable = it->second; // 使用引用避免拷贝

        // auto itt = innerMap.end();
        // itt--; 
        //过去16320ns(2 * RTT)的平均带宽
        // double totalSize = 0.0;
        // uint32_t totalInterval = 0;
        uint32_t time = Simulator::Now().GetTimeStep()-uint32_t(16320);
        // assert(realBW>=100);
        // 内层存在 flowKey：直接修改原对象
        // FlowPacketStampTime& existing = itt->second;
        // return existing.realBW;
        if(pktSize>100000){
            double historyBW = torTable.getHistoryBW(time,pktSize);
            if(historyBW <0){
                double accu_value = 0.0;
                uint32_t count = 0;
                for(auto itt : m_torTable){
                    uint32_t other_hostId = itt.first;
                    if(other_hostId == hostId){
                        continue;
                    }
                    auto other_torTable = it->second; // 使用引用避免拷贝
                    double other_historyBW = other_torTable.getHistoryBW(time,pktSize);
                    if(historyBW>0){
                        accu_value+=other_historyBW;
                        count++;
                    }
                }
                if(count>0){
                    return accu_value/count;
                }
            }
        }
        double realBW = torTable.getRealBW(time,pktSize);//bit/ns
        return realBW;
    }else{
        return UINT32_MAX;
    }
    // auto it = m_torTable.find(hostId);
    // if( it != m_torTable.end()){
    //     // 外层存在 hostNodeId：直接操作内层 map 的引用
    //     auto& innerMap = it->second; // 使用引用避免拷贝
    //     // auto itt = innerMap.end();
    //     // itt--; 
    //     //过去16320ns(2 * RTT)的平均带宽
    //     double totalSize = 0.0;
    //     uint32_t totalInterval = 0;
    //     auto itt = innerMap.end();
    //     while(itt!=innerMap.begin()){
    //         itt--;
    //         FlowPacketStampTime& existing = itt->second;
    //         if(NanoSeconds(existing.updateTime +16320)< Simulator::Now()){
    //             continue;
    //         }
    //         totalSize+=existing.totalPktSize;
    //         totalInterval += (existing.endTimeStamp - existing.beginTimeStamp);
    //         // totalInterval += ((totalInterval==0?totalSize:1000) * 8 / 100 + 1000); //第一个数据包的传输时间
    //     }
    //     double realBW = totalInterval==0?UINT32_MAX:totalSize *8/totalInterval;//bit/ns
    //     // assert(realBW>=100);
    //     // 内层存在 flowKey：直接修改原对象
    //     // FlowPacketStampTime& existing = itt->second;
    //     // return existing.realBW;
    //     return realBW;
    // }else{
    //     return UINT32_MAX;
    // }
}

uint32_t SwitchNode::GetTorDelay(uint32_t hostId, uint32_t pktSize)
{
    auto it = m_torTable.find(hostId);
    if( it != m_torTable.end()){
        // 外层存在 hostNodeId：直接操作内层 map 的引用
        auto& torTable = it->second; // 使用引用避免拷贝
        uint32_t queueLen = torTable.getQueueLen();
        Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(m_devices[torTable.getInDev()]);
        // uint32_t delay = ceil((queueLen>pktSize?2*pktSize:(pktSize + queueLen)) * 8.0 / (dev->GetDataRate().GetBitRate()/ 1000000000));
        uint32_t delay = ceil(queueLen* 8.0 / (dev->GetDataRate().GetBitRate()/ 1000000000));
    }
    return 0;
}

double SwitchNode::GetPktRate(uint32_t pktTypeId, uint32_t pktSize)
{
    auto it = m_pktTable.find(pktTypeId);
    if(it == m_pktTable.end()){
        return UINT32_MAX;
    }else{
        // // 外层存在 pktType：直接操作内层 map 的引用
        // auto& vec = it->second; // 使用引用避免拷贝-
        // //过去16320ns(2 * RTT)的平均带宽
        // double totalSize = 0.0;
        // uint32_t totalInterval = 0;
        // for(int i = vec.size()-1;i>=0;i--){
        //     FlowPacketStampTime fpst = vec[i];
        //     if(NanoSeconds(fpst.updateTime +16320)< Simulator::Now()){
        //         continue;
        //     }
        //     if(fpst.endTimeStamp > fpst.beginTimeStamp){
        //         totalSize+=fpst.totalPktSize;
        //         totalInterval += (fpst.endTimeStamp - fpst.beginTimeStamp);
        //     }
        // }

        // 外层存在 pktType：直接操作内层 map 的引用
        auto& pktTable = it->second; // 使用引用避免拷贝-
        // pktTable.removeOlderThan((Simulator::Now()-NanoSeconds(16320)).GetTimeStep());
        double realBW = pktTable.getRealBW((Simulator::Now()-NanoSeconds(16320)).GetTimeStep(), pktSize);
        return realBW;
    }
}

uint32_t SwitchNode::GetPktDelay(uint32_t pktTypeId, uint32_t pktNum)
{
    auto it = m_pktTable.find(pktTypeId);
    if(it == m_pktTable.end()){
        return 0;
    }else{
        auto& pktTable = it->second; // 使用引用避免拷贝-
        // if(pktNum<=3){
        //     return 0;
        // }
        // uint32_t latency = pktTable.getLatency((Simulator::Now()-NanoSeconds(16320)).GetTimeStep(), pktNum);
        // uint32_t latency = pktTable.getLatency((Simulator::Now()-NanoSeconds(5000)).GetTimeStep(), pktNum);
        // uint32_t queueLen = pktTable.getQueueLen();
        uint32_t queueLen = m_mmu->GetUsedPortBytes(pktTypeId);
        uint32_t portNum = m_mmu->GetUsedPortNum()+(queueLen==0?1:0);
        if(portNum > 128){
            portNum = 128;
        }
        // uint32_t totalQueueLen = pktTable.getTotalQueueLen();
        uint32_t totalQueueLen = m_mmu->GetUsedBufferTotal();
        // uint32_t totalQueueLen = pktTable.getTotalQueueLen();
        uint32_t latency = 0;
        if(totalQueueLen == 0){
            // latency = (pktNum) / ( 12.5 );
            latency = 0;
        }else{
            // latency = (queueLen + pktNum) / ( 12.5 * (queueLen + pktNum)/(totalQueueLen));
            // latency = double(totalQueueLen) / ( 12.5);
            latency = double(queueLen) / ( 12.5/portNum);
            // latency = (totalQueueLen / 100000)*(queueLen + pktNum) / ( 12.5 * (queueLen + pktNum)/totalQueueLen);
        }
        if(latency==0){
            latency = 0;
        }
        return uint32_t(ceil(latency*0.001));
    }
}

uint32_t SwitchNode::GetAvePktDelay(uint32_t pktTypeId)
{
    auto it = m_pktTable.find(pktTypeId);
    if(it == m_pktTable.end()){
        return 0;
    }else{
        auto& pktTable = it->second; // 使用引用避免拷贝-
        // uint32_t latency = pktTable.getLatency((Simulator::Now()-NanoSeconds(16320)).GetTimeStep(), pktNum);
        uint32_t latency = pktTable.getAveLatency();
        return latency;
    }
}

double SwitchNode::GetAvePktTp(uint32_t pktTypeId)
{
    auto it = m_pktTable.find(pktTypeId);
    if(it == m_pktTable.end()){
        return 100;
    }else{
        auto& pktTable = it->second; // 使用引用避免拷贝-
        // uint32_t latency = pktTable.getLatency((Simulator::Now()-NanoSeconds(16320)).GetTimeStep(), pktNum);
        double tp = pktTable.getAveTP();
        return tp;
    }
}
/********************************************
 *              MAIN LOGICS                 *
 *******************************************/

// This function can only be called in switch mode
bool SwitchNode::SwitchReceiveFromDevice(Ptr<NetDevice> device, Ptr<Packet> packet,
                                         CustomHeader &ch) {
    SendToDev(packet, ch);
    return true;
}

void SwitchNode::SendToDev(Ptr<Packet> p, CustomHeader &ch) {
    /** HIJACK: hijack the packet and run DoSwitchSend internally for Conga and ConWeave.
     * Note that DoLbConWeave() and DoLbConga() are flow-ECMP function for control packets
     * or intra-ToR traffic.
     */

    // Conga
    if (Settings::lb_mode == 3) {
        m_mmu->m_congaRouting.RouteInput(p, ch);
        return;
    }

    // ConWeave
    if (Settings::lb_mode == 9) {
        m_mmu->m_conweaveRouting.RouteInput(p, ch);
        return;
    }


    // ECMP
    if (Settings::lb_mode == 0) {
        EcmpDataTag ecmpDataTag;
        bool foundEcmpDataTag = p->PeekPacketTag(ecmpDataTag);
        if (foundEcmpDataTag){//有指定pathId就按pathId路由
            m_mmu->m_ecmpRouting.RouteInput(p, ch);
            return;
        }
    }
    // Others
    SendToDevContinue(p, ch);
}

void SwitchNode::SendToDevContinue(Ptr<Packet> p, CustomHeader &ch) {
    int idx = GetOutDev(p, ch);
    if (idx >= 0) {
        NS_ASSERT_MSG(m_devices[idx]->IsLinkUp(),
                      "The routing table look up should return link that is up");

        // determine the qIndex
        uint32_t qIndex;
        if (ch.l3Prot == 0xFF || ch.l3Prot == 0xFE ||
            (m_ackHighPrio &&
             (ch.l3Prot == 0xFD ||
              ch.l3Prot == 0xFC))) {  // QCN or PFC or ACK/NACK, go highest priority
            qIndex = 0;               // high priority
        } else {
            qIndex = (ch.l3Prot == 0x06 ? 1 : ch.udp.pg);  // if TCP, put to queue 1. Otherwise, it
                                                           // would be 3 (refer to trafficgen)
        }

        DoSwitchSend(p, ch, idx, qIndex);  // m_devices[idx]->SwitchSend(qIndex, p, ch);
        return;
    }
    std::cout << "WARNING - Drop occurs in SendToDevContinue()" << std::endl;
    return;  // Drop otherwise
}

int SwitchNode::GetOutDev(Ptr<Packet> p, CustomHeader &ch) {
    // look up entries
    auto entry = m_rtTable.find(ch.dip);

    // no matching entry
    if (entry == m_rtTable.end()) {
        std::cout << "[ERROR] Sw(" << m_id << ")," << PARSE_FIVE_TUPLE(ch)
                  << "No matching entry, so drop this packet at SwitchNode (l3Prot:" << ch.l3Prot
                  << ")" << std::endl;
        assert(false);
    }

    // entry found
    const auto &nexthops = entry->second;
    bool control_pkt =
        (ch.l3Prot == 0xFF || ch.l3Prot == 0xFE || ch.l3Prot == 0xFD || ch.l3Prot == 0xFC);

    if (Settings::lb_mode == 0 || control_pkt) {  // control packet (ACK, NACK, PFC, QCN)
        return DoLbFlowECMP(p, ch, nexthops);     // ECMP routing path decision (4-tuple)
    }

    switch (Settings::lb_mode) {
        case 2:
            return DoLbDrill(p, ch, nexthops);
        case 3:
            return DoLbConga(p, ch, nexthops); /** DUMMY: Do ECMP */
        case 6:
            return DoLbLetflow(p, ch, nexthops);
        case 9:
            return DoLbConWeave(p, ch, nexthops); /** DUMMY: Do ECMP */
        default:
            std::cout << "Unknown lb_mode(" << Settings::lb_mode << ")" << std::endl;
            assert(false);
    }
}

/*
 * The (possible) callback point when conweave dequeues packets from buffer
 */
void SwitchNode::DoSwitchSend(Ptr<Packet> p, CustomHeader &ch, uint32_t outDev, uint32_t qIndex) {
    // admission control
    FlowIdTag t;
    p->PeekPacketTag(t);
    uint32_t inDev = t.GetFlowId();

    if(this->m_id == 134)
    /** NOTE:
     * ConWeave control packets have the high priority as ACK/NACK/PFC/etc with qIndex = 0.
     */
    if (inDev == Settings::CONWEAVE_CTRL_DUMMY_INDEV) { // sanity check
        // ConWeave reply is on ACK protocol with high priority, so qIndex should be 0
        assert(qIndex == 0 && m_ackHighPrio == 1 && "ConWeave's reply packet follows ACK, so its qIndex should be 0");
    }

    if (qIndex != 0) {  // not highest priority
        if (m_mmu->CheckEgressAdmission(outDev, qIndex,
                                        p->GetSize())) {  // Egress Admission control
            if (m_mmu->CheckIngressAdmission(inDev, qIndex,
                                             p->GetSize())) {  // Ingress Admission control
                m_mmu->UpdateIngressAdmission(inDev, qIndex, p->GetSize());
                m_mmu->UpdateEgressAdmission(outDev, qIndex, p->GetSize());
            } else { /** DROP: At Ingress */
#if (0)
                // /** NOTE: logging dropped pkts */
                // std::cout << "LostPkt ingress - Sw(" << m_id << ")," << PARSE_FIVE_TUPLE(ch)
                //           << "L3Prot:" << ch.l3Prot
                //           << ",Size:" << p->GetSize()
                //           << ",At " << Simulator::Now() << std::endl;
#endif
                Settings::dropped_pkt_sw_ingress++;
                return;  // drop
            }
        } else { /** DROP: At Egress */
#if (0)
            // /** NOTE: logging dropped pkts */
            // std::cout << "LostPkt egress - Sw(" << m_id << ")," << PARSE_FIVE_TUPLE(ch)
            //           << "L3Prot:" << ch.l3Prot << ",Size:" << p->GetSize() << ",At "
            //           << Simulator::Now() << std::endl;
#endif
            Settings::dropped_pkt_sw_egress++;
            return;  // drop
        }

        CheckAndSendPfc(inDev, qIndex);
    }

    m_devices[outDev]->SwitchSend(qIndex, p, ch);
}

void SwitchNode::SwitchNotifyDequeue(uint32_t ifIndex, uint32_t qIndex, Ptr<Packet> p) {
    FlowIdTag t;
    p->PeekPacketTag(t);
    if (qIndex != 0) {
        uint32_t inDev = t.GetFlowId();
        if (inDev != Settings::CONWEAVE_CTRL_DUMMY_INDEV) {
            // NOTE: ConWeave's probe/reply does not need to pass inDev interface,
            // so skip for conweave's queued packets
            m_mmu->RemoveFromIngressAdmission(inDev, qIndex, p->GetSize());
        }
        m_mmu->RemoveFromEgressAdmission(ifIndex, qIndex, p->GetSize());
        if (m_ecnEnabled) {
            bool egressCongested = m_mmu->ShouldSendCN(ifIndex, qIndex);
            if (egressCongested) {
                PppHeader ppp;
                Ipv4Header h;
                p->RemoveHeader(ppp);
                p->RemoveHeader(h);
                h.SetEcn((Ipv4Header::EcnType)0x03);
                p->AddHeader(h);
                p->AddHeader(ppp);
            }
        }
        // NOTE: ConWeave's probe/reply does not need to pass inDev interface nhbb
        if (inDev != Settings::CONWEAVE_CTRL_DUMMY_INDEV) {
            CheckAndSendResume(inDev, qIndex);
        }
    }

    // HPCC's INT
    if (1) {
        uint8_t *buf = p->GetBuffer();
        if (buf[PppHeader::GetStaticSize() + 9] == 0x11) {  // udp packet
            IntHeader *ih = (IntHeader *)&buf[PppHeader::GetStaticSize() + 20 + 8 +
                                              6];  // ppp, ip, udp, SeqTs, INT
            Ptr<QbbNetDevice> dev = DynamicCast<QbbNetDevice>(m_devices[ifIndex]);
            if (m_ccMode == 3) {  // HPCC
                ih->PushHop(Simulator::Now().GetTimeStep(), m_txBytes[ifIndex],
                            dev->GetQueue()->GetNBytesTotal(), dev->GetDataRate().GetBitRate());
            }
        }
    }
    m_txBytes[ifIndex] += p->GetSize();
}

uint32_t SwitchNode::EcmpHash(const uint8_t *key, size_t len, uint32_t seed) {
    uint32_t h = seed;
    if (len > 3) {
        const uint32_t *key_x4 = (const uint32_t *)key;
        size_t i = len >> 2;
        do {
            uint32_t k = *key_x4++;
            k *= 0xcc9e2d51;
            k = (k << 15) | (k >> 17);
            k *= 0x1b873593;
            h ^= k;
            h = (h << 13) | (h >> 19);
            h += (h << 2) + 0xe6546b64;
        } while (--i);
        key = (const uint8_t *)key_x4;
    }
    if (len & 3) {
        size_t i = len & 3;
        uint32_t k = 0;
        key = &key[i - 1];
        do {
            k <<= 8;
            k |= *key--;
        } while (--i);
        k *= 0xcc9e2d51;
        k = (k << 15) | (k >> 17);
        k *= 0x1b873593;
        h ^= k;
    }
    h ^= len;
    h ^= h >> 16;
    h *= 0x85ebca6b;
    h ^= h >> 13;
    h *= 0xc2b2ae35;
    h ^= h >> 16;
    return h;
}

void SwitchNode::SetEcmpSeed(uint32_t seed) { m_ecmpSeed = seed; }

void SwitchNode::AddTableEntry(Ipv4Address &dstAddr, uint32_t intf_idx) {
    uint32_t dip = dstAddr.Get();
    m_rtTable[dip].push_back(intf_idx);
}

void SwitchNode::ClearTable() { m_rtTable.clear(); }

uint64_t SwitchNode::GetTxBytesOutDev(uint32_t outdev) {
    assert(outdev < pCnt);
    return m_txBytes[outdev];
}

void PktTable::insert(const FlowPacketStampTime& packet) {
    // flowMap.insert({packet.latency, packet});
    // if(flowMap.size()>5000){
    //     // 获取指向最后一个元素的反向迭代器
    //     auto rit = flowMap.rbegin();
    //     // 将反向迭代器向前移动n-1位（或到rend()）
    //     std::advance(rit, flowMap.size()-5000);

    //     // 将反向迭代器转换为正向迭代器（指向待删除范围的起始位置）
    //     auto eraseStart = rit.base(); // base() 返回下一个位置的正向迭代器
    //     // 删除区间 [eraseStart, flowMap.end())
    //     flowMap.erase(eraseStart, flowMap.end());
    // }
}

double PktTable::getRealBW(uint32_t minTime, uint32_t pktSize) {
    double totalSize = 0.0;
    uint32_t totalInterval = 0;
    for (auto& pair : flowMap) {
        auto time = pair.first;
        auto packet = pair.second;
        // std::cout << "updateTime: " << time 
        //           << ", FlowKey: " << packet.flowKey << "\n";
        // if(time<minTime){
        //     break;
        // }
        totalSize+=packet.totalPktSize;
        totalInterval += (packet.endTimeStamp - packet.beginTimeStamp);
        if(totalSize>pktSize){
            break;
        }
    }
    double realBW = totalInterval==0?UINT32_MAX:totalSize * 8/totalInterval; //bit/ns
    return realBW;
}


uint32_t PktTable::getLatency(uint32_t minTime, uint32_t pktNum) {
    // // 获取指向最后一个元素的反向迭代器
    // auto rit = flowMap.begin();
    // // 将反向迭代器向前移动n-1位（或到rend()）
    // std::advance(rit, ceil(flowMap.size()*0.1));
    // uint32_t latency = rit->first;
    // return latency;
    if(Simulator::Now().GetTimeStep() != curTime){
        curTime = Simulator::Now().GetTimeStep();
        cacheData.clear();
    }
    uint32_t latency = 0;
    // uint32_t temp =  Simulator::Now().GetTimeStep()-pktNum* 100;
    // minTime = std::min(minTime,temp);
    // if(cacheData.find(minTime) == cacheData.end()){
        uint32_t totalSize = 0;
        uint32_t totalInterval = 0;
        uint32_t count = 0;
        uint64_t ave_queue_len = 0;
        //统计过去5微秒内的平均队列长度，基于该长度估计等待时间
        for (const auto& pair : flowMap) {
            auto time = pair.first;
            auto packet = pair.second;
            // if(count == 0 && packet.queueLen ==0){
            //     break;
            // }
            // std::cout << "updateTime: " << time 
            //           << ", FlowKey: " << packet.flowKey << "\n";
            // if(time<minTime){
            //     break;
            // }
            // totalSize+=packet.totalPktSize;
            ave_queue_len +=packet.queueLen;
            count++;
            // totalInterval += (packet.endTimeStamp - packet.beginTimeStamp);
            // if(count>pktNum && time < minTime){
            if(time < minTime){
                break;
            }
        }
        if(count!=0){
            // latency = ceil((totalInterval+0.0)/count); //bit/ns
            latency = ceil((ave_queue_len+0.0)/count*(1000.0*8)/100); //bit/ns
        }
        cacheData[minTime] = latency;
    // }else{
    //     latency = cacheData[minTime];
    // }
    return latency;
}

    uint32_t PktTable::getAveLatency() {
        return ave_latency;
    }

    double PktTable::getAveTP() {
        // if(Simulator::Now().GetTimeStep()< 2001000000){
            // return 100;
        // }
        uint32_t interval = Simulator::Now().GetTimeStep() - end_tp;
        if(interval > 100000){
            //>100us
            return 100;
        }
        return (end_tp == begin_tp? 100 : (totalPktSize )/double(end_tp - begin_tp) * 8);
        // return ave_tp;
    }

    uint32_t PktTable:: getQueueLen(){
        return queueLen;
    }
    uint32_t PktTable:: getTotalQueueLen(){
        return totalQueueLen;
    }

    void PktTable::setQueueLen(uint32_t len){
        queueLen = len;
    }
    void PktTable::setTotalQueueLen(uint32_t len){
        totalQueueLen = len;
    }
} /* namespace ns3 */
