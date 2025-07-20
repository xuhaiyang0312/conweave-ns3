#ifndef SWITCH_NODE_H
#define SWITCH_NODE_H

#include <ns3/node.h>

#include <unordered_map>
#include <unordered_set>

#include "qbb-net-device.h"
#include "switch-mmu.h"

namespace ns3 {

struct FlowPacketStampTime{
        std::string flowKey;
        uint32_t beginTimeStamp;
        uint32_t endTimeStamp;
        uint32_t totalPktSize;
        double realBW;
        uint32_t updateTime;
};

class PktTable {
    private:
        std::multimap<uint32_t, FlowPacketStampTime, std::greater<uint32_t>> flowMap;
    public:
        // 插入并自动排序
        void insert(const FlowPacketStampTime& packet) {
            flowMap.insert({packet.updateTime, packet});
            if(flowMap.size()>10000){
                // 获取指向最后一个元素的反向迭代器
                auto rit = flowMap.rbegin();
                // 将反向迭代器向前移动n-1位（或到rend()）
                std::advance(rit, flowMap.size()-10000);

                // 将反向迭代器转换为正向迭代器（指向待删除范围的起始位置）
                auto eraseStart = rit.base(); // base() 返回下一个位置的正向迭代器
                // 删除区间 [eraseStart, flowMap.end())
                flowMap.erase(eraseStart, flowMap.end());
            }
        }
    
        // 删除所有 updateTime < minTime 的元素
        void removeOlderThan(uint32_t minTime) {
            auto it = flowMap.upper_bound(minTime); // 首个 >= minTime 的位置
            auto itt = flowMap.lower_bound(minTime); // 首个 >= minTime 的位置
            if(it!=flowMap.begin()){
                flowMap.erase(flowMap.begin(), it);     // 删除更小的元素
            }
        }
    
        // 打印（按 updateTime 降序）
        double getRealBW(uint32_t minTime, uint32_t pktSize) const {
            double totalSize = 0.0;
            uint32_t totalInterval = 0;
            for (const auto& [time, packet] : flowMap) {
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

        // 打印（按 updateTime 降序）
        uint32_t getLatency(uint32_t minTime, uint32_t pktSize) const {
            uint32_t totalSize = 0;
            uint32_t totalInterval = 0;
            uint32_t count = 0;
            for (const auto& [time, packet] : flowMap) {
                // std::cout << "updateTime: " << time 
                //           << ", FlowKey: " << packet.flowKey << "\n";
                // if(time<minTime){
                //     break;
                // }
                totalSize+=packet.totalPktSize;
                count++;
                totalInterval += (packet.endTimeStamp - packet.beginTimeStamp);
                if(totalSize>pktSize){
                    break;
                }
            }
            uint32_t latency = ceil(totalInterval/count); //bit/ns
            return latency;
        }


        // 删除所有 updateTime < minTime 的元素
        std::multimap<uint32_t, FlowPacketStampTime, std::greater<uint32_t>> GetFlowMap() {
            return flowMap;
        }
    };
    class TorTable {
        private:
            // 按 updateTime 降序存储（允许重复时间）
            std::multimap<uint32_t, FlowPacketStampTime, std::greater<uint32_t>> torTimeOrderMap;
        
            // 主键索引：flowKey → TimeMap 中的迭代器
            std::unordered_map<std::string, FlowPacketStampTime> torKeyMap;
        
        public:
        void insertOrUpdate(const FlowPacketStampTime& packet) {
            auto it = torKeyMap.find(packet.flowKey);
            
            // 若 Key 已存在：更新 endTimeStamp 并刷新时间索引
            if (it != torKeyMap.end()) {
                auto& oldPacket = it->second;
                // 若更新时间变化：删除旧时间节点，插入新节点
                torTimeOrderMap.erase(oldPacket.updateTime);                // 删除旧时间节点

                oldPacket.endTimeStamp = packet.endTimeStamp; // 更新结束时间
                oldPacket.updateTime = Simulator::Now().GetTimeStep();             // 更新其他字段（可选）
                oldPacket.totalPktSize +=packet.totalPktSize;
                uint32_t time_interval = oldPacket.endTimeStamp - oldPacket.beginTimeStamp;
                if (time_interval > 0) {
                    oldPacket.realBW = static_cast<double>(oldPacket.totalPktSize)*8  /time_interval; //bit/ns
                }

                torTimeOrderMap.insert({oldPacket.updateTime, oldPacket});
            } 
            // 新增数据
            else {
                auto timeIt = torTimeOrderMap.insert({packet.updateTime, packet});
                torKeyMap[packet.flowKey] = packet; // 记录迭代器到主键索引
            }
        }
        // 打印（按 updateTime 降序）
        double getRealBW(uint32_t minTime, uint32_t pktSize) const {
            double totalSize = 0.0;
            uint32_t totalInterval = 0;
            for (const auto& [time, packet] : torTimeOrderMap) {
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
            double realBW = totalInterval==0?UINT32_MAX:totalSize * 8/totalInterval; //bit/ns
            return realBW;
        }

    };
class SwitchNode : public Node {
    static const unsigned qCnt = 8;    // Number of queues/priorities used
    static const unsigned pCnt = 128;  // port 0 is not used so + 1	// Number of ports used
    uint32_t m_ecmpSeed;
    std::map<uint32_t, std::vector<int> >
        m_rtTable;  // map from ip address (u32) to possible ECMP port (index of dev)

    // monitor uplinks
    uint64_t m_txBytes[pCnt];  // counter of tx bytes, for HPCC
    //host到该节点的传输带宽 <nodeId<flowId,FlowPacketStampTime>>
    std::map<uint32_t, TorTable> m_torTable; 

    //pkt进出交换机的间隔时间 <pktTypeId,FlowPacketStampTime>
    std::map<uint32_t, PktTable> m_pktTable; 

   protected:
    bool m_ecnEnabled;
    uint32_t m_ccMode;
    uint32_t m_ackHighPrio;  // set high priority for ACK/NACK

   private:
    int GetOutDev(Ptr<Packet>, CustomHeader &ch);
    void SendToDev(Ptr<Packet> p, CustomHeader &ch);
    void SendToDevContinue(Ptr<Packet> p, CustomHeader &ch);
    static uint32_t EcmpHash(const uint8_t *key, size_t len, uint32_t seed);
    void CheckAndSendPfc(uint32_t inDev, uint32_t qIndex);
    void CheckAndSendResume(uint32_t inDev, uint32_t qIndex);

    /* Sending packet to Egress port */
    void DoSwitchSend(Ptr<Packet> p, CustomHeader &ch, uint32_t outDev, uint32_t qIndex);

    /*----- Load balancer -----*/
    // Flow ECMP (lb_mode = 0)
    uint32_t DoLbFlowECMP(Ptr<const Packet> p, const CustomHeader &ch,
                          const std::vector<int> &nexthops);
    // DRILL (lb_mode = 2)
    uint32_t DoLbDrill(Ptr<const Packet> p, const CustomHeader &ch,
                       const std::vector<int> &nexthops);     // choose egress port
    uint32_t m_drill_candidate;                               // always 2 (power of two)
    std::map<uint32_t, uint32_t> m_previousBestInterfaceMap;  // <dip, previousBestInterface>
    uint32_t CalculateInterfaceLoad(uint32_t interface);      // Get the load of a interface
    // Conga (lb_mode = 3)
    uint32_t DoLbConga(Ptr<Packet> p, CustomHeader &ch, const std::vector<int> &nexthops);
    // Conga (lb_mode = 6)
    uint32_t DoLbLetflow(Ptr<Packet> p, CustomHeader &ch, const std::vector<int> &nexthops);
    // ConWeave (lb_mode = 9)
    uint32_t DoLbConWeave(Ptr<const Packet> p, const CustomHeader &ch,
                           const std::vector<int> &nexthops);  // dummy

   public:
    // Ptr<BroadcomNode> m_broadcom;
    Ptr<SwitchMmu> m_mmu;
    bool m_isToR;                                 // true if ToR switch
    std::unordered_set<uint32_t> m_isToR_hostIP;  // host's IP connected to this ToR

    static TypeId GetTypeId(void);
    SwitchNode();
    void SetEcmpSeed(uint32_t seed);
    void AddTableEntry(Ipv4Address &dstAddr, uint32_t intf_idx);
    void ClearTable();
    bool SwitchReceiveFromDevice(Ptr<NetDevice> device, Ptr<Packet> packet, CustomHeader &ch);
    void SwitchNotifyDequeue(uint32_t ifIndex, uint32_t qIndex, Ptr<Packet> p);
    uint64_t GetTxBytesOutDev(uint32_t outdev);
    void UpdateTorTable(uint32_t hostNodeId, std::string flowKey, uint32_t ts, uint32_t pkt_size);
    void UpdatePktTable(uint32_t pktType, std::uint32_t enqueueTime, uint32_t dequeueTime, uint32_t pktSize);
    // void PrintPktTable() const;
    // void PrintTorTable() const;
    double GetTorRate(uint32_t hostId, uint32_t pktSize);
    double GetPktRate(uint32_t pktTypeId, uint32_t pktSize);
    uint32_t GetPktDelay(uint32_t pktTypeId, uint32_t pktSize);
};

} /* namespace ns3 */

#endif /* SWITCH_NODE_H */
