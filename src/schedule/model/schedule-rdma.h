#ifndef SCHEDULE_RDMA_H
#define SCHEDULE_RDMA_H

#include <map>
#include <queue>
#include <unordered_map>
#include <vector>
#include "ns3/address.h"
#include "ns3/callback.h"
#include "ns3/custom-header.h"
#include "ns3/event-id.h"
#include "ns3/log.h"
#include "ns3/net-device.h"
#include "ns3/object.h"
#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/settings.h"
#include "ns3/simulator.h"
#include "ns3/network-monitor.h"
#include "ns3/network-path.h"
#include "ns3/work-queue-element.h"
#include "ns3/utility-function.h"
#include "ns3/schedule-utils.h"
#include "ns3/rdma-hw.h"
namespace ns3 {

// 定义 scheduleRDMA 类（继承自 Object）
class ScheduleRDMA : public Object {
public:
    
    std::vector<Ptr<WQE>> WQEs; //节点内待调度的WQE
    Ptr<NetworkMonitor> network;
    Ptr<UtilityFunction> uf;
        uint32_t roundMax, C; //C : 当前剩余 
    uint32_t Capacity; //上限(固定)
    std::vector<Ptr<WQE>> finishedWQEs; //已调度的WQE(可能未完成)
    std::vector<Ptr<WQE>> arrivedWQEs; // 已经到达的WQE(可能未调度)
    // <dstTorId,<size,WQE>> 根据size排序的arrivedWQEs
    std::map<uint32_t,std::multimap<uint32_t,Ptr<WQE>,std::less<uint32_t>>> arrivedWQEMap;
    std::map<std::uint32_t, Ptr<WQE>> WQEMap;
    Ptr<Node> node;
    std::unordered_map<std::uint32_t, Ptr<Node>> nodeMap;
    uint32_t curRound;
    //0: Round-by-Round 1: FCFS 2. EDF (Earliest Deadline First)
    uint32_t schedulePolicy;
    bool Cflag;
    bool needTimeSlot; //是否需要下一轮timeSlot
    std::set<uint32_t> needTimeSlotSet; //是否需要下一轮timeSlot
    std::map<uint32_t,std::vector<uint32_t>> selectedPath; // <dst, {pathIndex1,pathIndex2,...}>
    std::map<uint32_t,std::map<uint32_t,uint32_t,std::greater<uint32_t>>> selectedPathCount; // <dst, <pathIndex,count>>
    // 构造函数
    ScheduleRDMA();
    static TypeId GetTypeId (void);
    void Init(std::vector<Ptr<WQE>> WQEs_value, Ptr<NetworkMonitor> network_value, 
        Ptr<UtilityFunction> uf_value, uint32_t roundMax_value, uint32_t C_value);

    // 打印路径信息
    void print() const;

    std::vector<Ptr<WQE>> schedule();
    std::vector<Ptr<WQE>> RoundbyRound(uint32_t round);
    std::vector<Ptr<WQE>> FCFS_ECMP();
    std::vector<Ptr<WQE>> FCFS_RoundRobin();
    std::vector<Ptr<WQE>> Non_delayScheduling();
    std::vector<Ptr<WQE>> DirectSchedule();
    std::vector<Ptr<WQE>> CreditSchedule();
    void CIncrement(uint32_t incValue);

    void CDecrement(uint32_t decValue);

    void updateIdleTime(Ptr<WQE> wqe);
    void addArrivedWQE(Ptr<WQE> wqe);
    void deleteArrivedWQE(Ptr<WQE> wqe);
    void setCongested();
    void setResumed();
};

} // namespace ns3

#endif // scheduleRDMA