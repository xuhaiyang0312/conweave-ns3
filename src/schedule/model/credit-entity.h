#ifndef CREDIT_ENTITY_H
#define CREDIT_ENTITY_H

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

namespace ns3 {

// 定义 NetworkPath 类（继承自 Object）
class CreditEntity : public Object {
public:
    //credit-based strategy
    uint32_t CMax = 10;
    uint32_t credit= CMax;
    std::vector<uint32_t> targetList= {6,10,14};
    uint32_t updatePhaseInterval= 4000000;
    uint32_t stablePhaseInterval= targetList.size() * stablePhaseInterval;
    uint32_t P= 0;
    uint32_t P_opt= 0;
    uint32_t target_opt= targetList[0];
    uint32_t target= targetList[0];
    uint32_t cur_phase = 0;
    // 构造函数
    CreditEntity();

    void credit_Update();
    void credit_SmartPollCQ();
    bool credit_SmartPostSend();
    void credit_UpdateCMax(uint32_t target);
};

} // namespace ns3

#endif // NETWORK_MONITOR_H