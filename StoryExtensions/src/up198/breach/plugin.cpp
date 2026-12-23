// SPDX-License-Identifier: GPL-3.0-or-later
#include "flow.hpp"
namespace {
breach::Game game;
breach::Session<breach::Game> session{game};
vise_handle_t handle{};
void VISE_CALL frame(void*,double){
    if(game.fault)return;
    if(!game.base&&!game.bind())return;
    session.step();
    if(game.fault)session.shutdown("宿主异常，停止处理");
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host,vise_plugin_info_v1* info){
    if(!info||!vise_host_compatible(host))return VISE_ERR_ABI_MISMATCH;
    if(!host->invoke_native||!host->register_tick||!host->unregister_tick||!host->target_image)return VISE_ERR_UNAVAILABLE;
    if(vise_handle_valid(handle))return VISE_ERR_ALREADY_REGISTERED;
    *info={sizeof(*info),VISE_ABI_MAJOR,VISE_ABI_MINOR,{"DoorBreach",10},{"0.1.1",5},{"StoryExtensions",15}};
    game.api=host;
    return host->register_tick(host->ctx,frame,nullptr,&handle);
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host){
    if(host&&host==game.api&&vise_handle_valid(handle)){
        host->unregister_tick(host->ctx,handle);
        session.shutdown("卸载，释放门锁");
        handle={};game.api=nullptr;
    }
}
