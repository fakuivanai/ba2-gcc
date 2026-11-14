/* Layout checks use the installed SDK headers without copying their contents. */
#include "jendefs.h"
#include "zcl.h"
#define ABI_SIZE(T) sizeof(T), __alignof__(T)
#define ABI_OFFSET(T, member) __builtin_offsetof(T, member)
const uint32 sdk_layout_words[] __attribute__((section(".sdk_layout"),used)) = {
    0x42413202,
    ABI_SIZE(bool_t), ABI_SIZE(uint64), ABI_SIZE(teZCL_Status),
    ABI_SIZE(teZCL_ZCLAttributeType), ABI_SIZE(ZPS_tsAfEvent),
    ABI_SIZE(ZPS_tuAfEventData), ABI_SIZE(tsZCL_AttributeDefinition),
    ABI_SIZE(tsZCL_CommandDefinition), ABI_SIZE(tsZCL_ClusterDefinition),
    ABI_SIZE(tsZCL_ClusterInstance), ABI_SIZE(tsZCL_EndPointDefinition),
    ABI_OFFSET(tsZCL_AttributeDefinition,eAttributeDataType),
    ABI_OFFSET(tsZCL_AttributeDefinition,u16OffsetFromStructBase),
    ABI_OFFSET(tsZCL_ClusterDefinition,psAttributeDefinition),
    ABI_OFFSET(tsZCL_ClusterInstance,psClusterDefinition),
    ABI_OFFSET(tsZCL_ClusterInstance,pCustomcallCallBackFunction),
    ABI_OFFSET(tsZCL_EndPointDefinition,u16NumberOfClusters),
    ABI_OFFSET(tsZCL_EndPointDefinition,psClusterInstance),
    ABI_OFFSET(tsZCL_EndPointDefinition,pCallBackFunctions)
};
