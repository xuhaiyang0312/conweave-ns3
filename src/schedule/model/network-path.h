#ifndef NETWORK_PATH_H
#define NETWORK_PATH_H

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
#include "ns3/credit-entity.h"

namespace ns3 {

// 定义 NetworkPath 类（继承自 Object）
class NetworkPath : public Object {
public:
    uint32_t id;  
    uint32_t src;            // 源节点 ID
    uint32_t dst;            // 目标节点 ID
    uint32_t velocity;       // 路径传输速率
    // uint32_t idleStartTime;  // 路径开始空闲的时间戳
    std::vector<uint32_t> vHistory; // 历史状态记录
    std::unordered_map<std::string, uint32_t> idleStartTime; // 路径开始空闲的时间戳 <"src,dst,pathId", time>
    uint32_t hopNum; //共需多少跳，用于计算延迟 
    uint32_t delay; //链路传输延迟(固定)
    std::vector<double> velocityList; //每一段链路的实时传输带宽
    std::unordered_map<std::string, uint32_t> load; //当前路径的任务数量
    std::string route; //路径 srcTorId,..,dstTorId
    // 构造函数
    NetworkPath();
    
    std::string getIdleKey(uint32_t src, uint32_t dst, uint32_t pathId);
    bool isValiable(std::string idleKey);
    uint32_t getLoad(std::string idleKey);
    void increaseLoad(std::string idleKey);
    void decreaseLoad(std::string idleKey);
    // 打印路径信息
    void print() const;

    std::unordered_map<std::string, Ptr<CreditEntity>> creditData;
    Ptr<CreditEntity> getCreditData(std::string idleKey);
};

} // namespace ns3

#endif // NETWORK_MONITOR_H