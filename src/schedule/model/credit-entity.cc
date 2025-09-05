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
#include "network-path.h"

#include <time.h>
#include <fstream>
#include <iostream>
#include <unordered_map>
#include <cmath> // 包含cmath头文件以使用pow函数
#include <cstdint>
#include <algorithm>
#include "ns3/work-queue-element.h"
NS_LOG_COMPONENT_DEFINE ("Credit-Entity");

using namespace ns3;
using namespace std;
namespace ns3 {
    CreditEntity::CreditEntity()  {
        CMax = 10;
        credit= CMax;
        targetList= {6,10,14};
        updatePhaseInterval= 4000000;
        stablePhaseInterval= targetList.size() * updatePhaseInterval;
        P= 0;
        P_opt= 0;
        target_opt= targetList[0];
        target= targetList[0];
        cur_phase = 0;
        credit_Update();
    }
    void CreditEntity::credit_Update(){
        if(cur_phase>0){
            if(P >= P_opt){
                P_opt = P;
                target_opt = target;
            }
        }
        P = 0;
        if(cur_phase >= targetList.size()){
            //update phase
            credit_UpdateCMax(target_opt);
            target_opt = 0;
            P_opt = 0;
            P = 0;
            target = targetList[0];
            cur_phase = 0;
            Simulator::Schedule(NanoSeconds(stablePhaseInterval),&CreditEntity::credit_Update,this);
        }else{
            target = targetList[cur_phase];
            credit_UpdateCMax(target);
            cur_phase ++;
            Simulator::Schedule(NanoSeconds(updatePhaseInterval),&CreditEntity::credit_Update,this);
        }
    }

    void CreditEntity::credit_SmartPollCQ(){
        credit = max(CMax,credit+1);
        P++;
    }

    bool CreditEntity::credit_SmartPostSend(){
        if(credit >0){
            credit --;
            return true;
        }
        return false;
    }

    void CreditEntity::credit_UpdateCMax(uint32_t target){
        if(target >CMax){
            credit +=(target - CMax);
        }else{
            credit -=(CMax - target);
        }
        CMax = target;
    }
}