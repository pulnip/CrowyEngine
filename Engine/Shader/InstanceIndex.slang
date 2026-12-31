#pragma once

// Slang's Metal target maps SV_InstanceID to [[instance_id]], which counts from
// base_instance (InstanceIdSpike)
uint zeroBasedInstanceID(uint instanceID, uint baseInstance){
    __target_switch{
    case metal: return instanceID - baseInstance;
    default: return instanceID;
    }
}
