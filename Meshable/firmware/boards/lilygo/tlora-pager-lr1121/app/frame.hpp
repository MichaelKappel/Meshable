#pragma once
#include "controller.hpp"
#include <array>
#include <cstdio>
namespace meshable::pager_app {
// Fixed 480x222 logical canvas: 60 columns at 8 pixels, 13 rows at 16 pixels.
// Not a font or display driver. No heap allocation, all untrusted bytes sanitized.
struct Frame {
    static constexpr std::size_t cols=60, rows=13, width=480, height=222;
    std::array<std::array<char,cols+1>,rows> lines{};
    std::array<bool,rows> focused{}; // controller-owned; never inferred from user text
    bool blank{};
    unsigned brightness{75};
    void put(std::size_t row, std::string_view text,bool focus=false) noexcept {
        if(row>=rows)return;
        auto& line=lines[row];line.fill(0);focused[row]=focus;
        for(std::size_t i=0;i<text.size() && i<cols;++i){
            const auto c=static_cast<unsigned char>(text[i]);line[i]=c>=32&&c<=126?static_cast<char>(c):'?';
        }
    }
    void wrap(std::size_t row, std::size_t limit, std::string_view text) noexcept {
        while(limit-- && !text.empty() && row<rows){put(row++,text.substr(0,cols));text.remove_prefix(text.size()<cols?text.size():cols);}
    }
};
inline const char* frame_network(dualmesh::Network n) noexcept {return n==dualmesh::Network::meshcore?"MeshCore":"Meshtastic";}
inline const char* frame_delivery(dualmesh::Delivery d) noexcept {
    using dualmesh::Delivery;
    switch(d){case Delivery::queued:return "queued";case Delivery::submitted:return "submitted; not delivered";
        case Delivery::failed:return "rejected";case Delivery::deferred:return "deferred; not accepted";
        case Delivery::uncertain:return "uncertain; not retried";}
    return "unknown";
}
inline Frame make_frame(Shell& shell, const Controller& controls, pager_monitor::Millis now, std::uint32_t alert_failures=0, std::uint32_t tone_failures=0,std::uint32_t suppressed_alerts=0) noexcept {
    Frame frame{};auto energy=controls.energy();frame.blank=!energy.screen;frame.brightness=controls.settings().value().brightness;
    if(frame.blank)return frame;
    const auto status=shell.status();const auto power=shell.battery(now);char line[61]{};
    std::snprintf(line,sizeof(line),"meshable. | %s | %s",energy.mode==EnergyMode::saver?"ENERGY SAVER ON":"Energy Saver OFF",status.release_pending?"RADIO BLOCKED":status.active?frame_network(*status.active):"Offline");frame.put(0,line);
    char battery[12]="unknown";if(power.battery)std::snprintf(battery,sizeof(battery),"%u%%",unsigned(power.battery->percent));
    std::snprintf(line,sizeof(line),"Battery %s | MT:%zu MC:%zu In:%zu%s",battery,status.meshtastic_pending,status.meshcore_pending,status.inbox_pending,energy.message_sound?"":" | MUTE");if(status.inbox_rejected){std::snprintf(line,sizeof(line),"Bat %s MT:%zu MC:%zu In:%zu Miss:%lu%s",battery,status.meshtastic_pending,status.meshcore_pending,status.inbox_pending,static_cast<unsigned long>(status.inbox_rejected),energy.message_sound?"":" MUTE");}frame.put(1,line);
    switch(status.screen){
        case Screen::home: {
            const char* const items[]={"Networks","Compose Meshtastic","Compose MeshCore","Inbox","Power","Diagnostics","Settings","SD workspace",controls.countdown().state()==CountdownState::expired?"Timer: EXPIRED":controls.countdown().state()==CountdownState::running||controls.countdown().state()==CountdownState::starting?"Timer: active":controls.countdown().state()==CountdownState::clock_fault?"Timer: clock fault":"Countdown timer",energy.mode==EnergyMode::saver?"Energy Saver: ON (select to disable)":"Energy Saver: OFF (select to enable)"};
            for(std::size_t i=0;i<home_items;++i){std::snprintf(line,sizeof(line),"%c %s",controls.focus_index()==i?'>':' ',items[i]);frame.put(2+i,line,controls.focus_index()==i);} break;}
        case Screen::countdown: {
            const auto& timer=controls.countdown();
            frame.put(2,"Countdown | RAM only | Not a safety alarm");
            switch(timer.state()){
                case CountdownState::ready:
                    std::snprintf(line,sizeof(line),"> %u minutes",timer.minutes());frame.put(4,line,true);
                    frame.put(6,"Wheel: duration | Select: start");break;
                case CountdownState::starting:
                case CountdownState::running: {
                    const auto seconds=timer.seconds_remaining();
                    std::snprintf(line,sizeof(line),"%s %llu:%02llu remaining",timer.state()==CountdownState::starting?"Starting":"Running",static_cast<unsigned long long>(seconds/60),static_cast<unsigned long long>(seconds%60));frame.put(4,line);
                    frame.put(6,"Confirm: cancel | Back: keep running");break;}
                case CountdownState::expired:
                    frame.put(4,"TIMER EXPIRED");
                    frame.put(5,timer.alert()==CountdownAlert::accepted?"Sound request accepted; not audible proof":timer.alert()==CountdownAlert::suppressed?"Sound suppressed (mute / volume zero)":timer.alert()==CountdownAlert::rejected?"Sound request rejected; no retry":"Sound request pending");
                    frame.put(6,"Confirm: acknowledge | No repeat");frame.put(7,"Already queued sound may still play");break;
                case CountdownState::clock_fault:
                    frame.put(4,"Clock fault: timer unavailable");frame.put(6,"No alarm inferred from uncertain time");break;
            }
            frame.put(8,"Screen off / Saver do not stop the timer");
            frame.put(9,"Mute independent | No restart recovery");break;}
        case Screen::networks: {
            constexpr const char* items[]={"Meshtastic","MeshCore","Offline / Recover","Queued outbox"};
            for(std::size_t i=0;i<network_items;++i){std::snprintf(line,sizeof(line),"%c %s",controls.focus_index()==i?'>':' ',items[i]);frame.put(3+i,line,controls.focus_index()==i);}break;}
        case Screen::compose:case Screen::review:
            std::snprintf(line,sizeof(line),"%s | %s",status.screen==Screen::review?"Review before queueing":"Compose",shell.draft_network()?frame_network(*shell.draft_network()):"Unknown");frame.put(2,line);
            frame.put(3,shell.field()==Field::destination&&status.screen==Screen::compose?"> Destination":"Destination",shell.field()==Field::destination&&status.screen==Screen::compose);frame.wrap(4,2,shell.destination());
            frame.put(6,shell.field()==Field::body&&status.screen==Screen::compose?"> Message":"Message",shell.field()==Field::body&&status.screen==Screen::compose);frame.wrap(7,3,shell.text());
            frame.put(10,status.screen==Screen::review?"Confirm queues only; Back edits":"Select changes field / reviews");break;
        case Screen::outbox:{
            dualmesh::Message msg{};const auto count=status.meshtastic_pending+status.meshcore_pending;
            std::snprintf(line,sizeof(line),"Queued outbox | %zu/%zu | RAM only",shell.outbox_position(),count);frame.put(2,line);
            if(shell.read_outbox(msg)){
                std::snprintf(line,sizeof(line),"#%lu %s | Not submitted",static_cast<unsigned long>(msg.id),frame_network(msg.network));frame.put(3,line);
                frame.wrap(4,2,msg.destination.view());frame.wrap(6,3,msg.text.view());
                frame.put(9,shell.outbox_cancel_armed()?"Cancel review: queue only; TX may proceed":"Select reviews cancellation; wheel browses");
                frame.put(10,shell.outbox_cancel_armed()?"Confirm cancels exact ID | Back keeps":"Cannot retract submitted or uncertain messages");
            }else{frame.put(4,count?"Selected item gone; rotate to select":"No queued messages");frame.put(10,"Back: networks");}
            break;}
        case Screen::inbox:{
            dualmesh::IncomingMessage msg{};
            std::snprintf(line,sizeof(line),"%s | %zu/%zu matches | Type to filter",shell.sender_scope()?"Sender view":"Inbox",shell.inbox_position(),shell.inbox_matches());frame.put(2,line);
            std::snprintf(line,sizeof(line),"Find: %.*s",int(shell.inbox_query().size()),shell.inbox_query().data());frame.put(3,line);
            if(shell.read(msg)){
                std::snprintf(line,sizeof(line),"%s | Sender unverified",frame_network(msg.network));frame.put(4,line);frame.wrap(5,2,msg.sender.view());frame.wrap(7,3,msg.text.view());
                frame.put(10,shell.sender_scope()?"Back: inbox | Select reply | Dismiss removes":"Confirm: sender view | Select reply | Dismiss removes");
            }else{
                frame.put(4,status.inbox_pending?"No selected match; turn wheel or edit filter":"Inbox empty");
                if(auto network=shell.sender_scope_network()){
                    std::snprintf(line,sizeof(line),"%s | Sender unverified",frame_network(*network));frame.put(5,line);
                    frame.wrap(6,2,shell.sender_scope_peer());frame.put(10,"Back: inbox | Type or erase to change filter");
                }
            }
            break;}
        case Screen::power:
            frame.put(2,"Power monitor");if(power.battery){const auto& b=*power.battery;std::snprintf(line,sizeof(line),"%u mV | %ld mA",unsigned(b.millivolts),static_cast<long>(b.milliamps));frame.put(3,line);std::snprintf(line,sizeof(line),"%u / %u mAh",unsigned(b.remaining_mah),unsigned(b.full_mah));frame.put(4,line);}else frame.put(3,power.gauge_state==pager_monitor::State::sampling?"Sampling battery...":"Gauge unavailable or expired");
            frame.put(6,power.charger_state==pager_monitor::State::fresh?"Candidate inhibited configuration observed":power.charger_state==pager_monitor::State::sampling?"Sampling charger...":"Charger observation unavailable / mismatch");break;
        case Screen::settings: {
            const auto& prefs=controls.settings().value();frame.put(2,"Device settings | select to change");
            const auto mark=[&](unsigned i){return controls.focus_index()==i?'>':' ';};
            std::snprintf(line,sizeof(line),"%c Brightness: %u%%",mark(0),unsigned(prefs.brightness));frame.put(3,line,controls.focus_index()==0);
            std::snprintf(line,sizeof(line),"%c Alert volume: %u%%",mark(1),unsigned(prefs.volume));frame.put(4,line,controls.focus_index()==1);
            std::snprintf(line,sizeof(line),"%c Keyboard light: %s",mark(2),prefs.keyboard_light?"ON":"OFF");frame.put(5,line,controls.focus_index()==2);
            std::snprintf(line,sizeof(line),"%c Explicit mute: %s",mark(3),prefs.mute?"ON":"OFF");frame.put(6,line,controls.focus_index()==3);
            std::snprintf(line,sizeof(line),"%c Save settings to SD",mark(4));frame.put(7,line,controls.focus_index()==4);
            std::snprintf(line,sizeof(line),"%c Reload settings from SD",mark(5));frame.put(8,line,controls.focus_index()==5);
            const char* state="Not saved";switch(controls.settings().status()){
                case SettingsStatus::loaded:state="Loaded";break;case SettingsStatus::dirty:state="Unsaved changes";break;
                case SettingsStatus::load_requested:state="Reload requested; awaiting SD";break;
                case SettingsStatus::recovered:state="Recovered older SD record; repair required";break;
                case SettingsStatus::save_requested:state="Save requested; awaiting storage";break;
                case SettingsStatus::saved:state="Saved and read back";break;case SettingsStatus::unavailable:state="Storage unavailable";break;
                case SettingsStatus::missing:state="No saved SD settings";break;case SettingsStatus::invalid:state="Invalid stored settings";break;case SettingsStatus::failed:state="Save failed; live values retained";break;
                default:break;
            }frame.put(9,state);frame.put(10,"Saver never changes mute or preferred volume");break;}
        case Screen::workspace:{
            const auto* w=shell.workspace();frame.put(2,"SD workspace | plaintext; keep card private");
            if(!w){frame.put(3,"Workspace unavailable");break;}
            const char* items[]={"Message history","Contacts","Open saved draft",w->recording()?"Archive ON (select to disable)":"Archive OFF (select to enable)","Save workspace to SD",controls.initialization_offered()?"Initialize SD (erase warning)":"Initialize SD unavailable"};
            for(std::size_t i=0;i<workspace_items;++i){std::snprintf(line,sizeof(line),"%c %s",controls.focus_index()==i?'>':' ',items[i]);frame.put(3+i,line,controls.focus_index()==i);}
            const char* state="SD unavailable";switch(controls.workspace_status()){
                case WorkspaceStatus::missing:state="No saved workspace";break;case WorkspaceStatus::loaded:state="Loaded from SD";break;
                case WorkspaceStatus::recovered:state="Recovered; writes locked";break;case WorkspaceStatus::invalid:state="Invalid; writes locked";break;
                case WorkspaceStatus::requested:state="Save requested";break;case WorkspaceStatus::saved:state="Last save read back";break;
                case WorkspaceStatus::failed:state="Save failed; RAM retained";break;default:break;}
            frame.put(9,state);std::snprintf(line,sizeof(line),"History %zu/%zu | Contacts %zu/%zu | Draft %s",w->history_size(),history_capacity,w->contact_size(),contact_capacity,w->draft()?"yes":"no");frame.put(10,controls.contact_changes_pending()?"Contact changes in RAM; explicit SD save required":line);break;}
        case Screen::sd_initialize:
            frame.put(2,"Initialize SD | ERASES ALL CARD DATA");frame.put(3,"Back up files first. Back cancels.");
            if(!controls.initialization_armed()){frame.put(5,"Review canceled; return to workspace");break;}
            if(status.active||status.release_pending){frame.put(5,"Network active or release uncertain");frame.put(6,"Cancel; choose offline maintenance explicitly");break;}
            frame.put(5,"Type ERASE SD then Confirm");frame.put(6,controls.initialization_phrase());
            frame.put(8,controls.initialization_requested()?"Request pending; physical formatter not enabled":"Requires verified exclusive media access");break;
        case Screen::history:{
            const auto* w=shell.workspace();const auto* entry=shell.read_history();
            frame.put(2,"History | archived, not live inbox/outbox");
            std::snprintf(line,sizeof(line),"Find: %.*s",int(shell.history_query().size()),shell.history_query().data());frame.put(3,line);
            if(!entry){frame.put(4,"No archived match; type or turn wheel");break;}
            std::snprintf(line,sizeof(line),"%zu/%zu | %s | %s",shell.history_position(),shell.history_matches_count(),frame_network(entry->network),entry->kind==HistoryKind::received?"RX":"Queued (not delivered)");frame.put(4,line);
            frame.wrap(5,2,entry->peer.view());frame.wrap(7,3,entry->body.view());std::snprintf(line,sizeof(line),"Wheel browse | Type to filter | Losses: %lu",static_cast<unsigned long>(w->dropped()));frame.put(10,line);break;}
        case Screen::contacts:{
            const auto* w=shell.workspace();const auto* c=w?w->contact(controls.focus_index()):nullptr;
            frame.put(2,"Contacts | network-qualified");if(controls.contact_changes_pending())frame.put(9,"RAM changes; explicit SD save required");if(!c){frame.put(3,w&&controls.focus_index()==w->contact_size()&&w->contact_size()<contact_capacity?"Add contact | Select to edit":"No selected contact");break;}
            std::snprintf(line,sizeof(line),"%zu/%zu | %s",controls.focus_index()+1,w->contact_size(),frame_network(c->network));frame.put(3,line);
            frame.wrap(4,2,c->label.view());frame.wrap(7,2,c->peer.view());frame.put(10,"Select compose | Confirm rename | Wheel browse");break;}
        case Screen::contact_edit:{
            const auto& c=shell.editing_contact();const auto f=shell.contact_field();
            frame.put(2,shell.renaming_contact()?"Rename local label | identity unverified":"Add contact | identity unverified");
            frame.put(3,frame_network(c.network),f==ContactField::network);
            frame.put(4,"Address",f==ContactField::peer);frame.wrap(5,2,c.peer.view());
            frame.put(7,"Label",f==ContactField::label);frame.wrap(8,2,c.label.view());
            switch(shell.contact_error()){
                case ContactEditError::none:break;
                case ContactEditError::incomplete:frame.put(9,"Address and label required");break;
                case ContactEditError::duplicate:frame.put(9,"Contact exists; Back and rename instead");break;
                case ContactEditError::changed:frame.put(9,"Contact changed; Back and reopen");break;
                case ContactEditError::full:frame.put(9,"Contacts full; nothing added");break;
                case ContactEditError::invalid:frame.put(9,"Invalid contact; nothing changed");break;
            }
            frame.put(10,shell.renaming_contact()?"Confirm applies RAM | Back cancels":"Wheel: field | Select: network | Confirm: RAM | Back: cancel");break;}
        case Screen::diagnostics:
            frame.put(2,"Diagnostics | physical support unverified");std::snprintf(line,sizeof(line),"Alert requests rejected: %lu",static_cast<unsigned long>(alert_failures));frame.put(3,line);std::snprintf(line,sizeof(line),"Tone failures: %lu",static_cast<unsigned long>(tone_failures));frame.put(5,line);frame.put(4,controls.energy_clock_fault()?"Energy clock fault":"Energy clock OK");std::snprintf(line,sizeof(line),"RX not retained in inbox: %lu",static_cast<unsigned long>(status.inbox_rejected));frame.put(6,line);if(const auto* w=shell.workspace()){std::snprintf(line,sizeof(line),"Archive recording rejects: %lu",static_cast<unsigned long>(w->dropped()));frame.put(7,line);}std::snprintf(line,sizeof(line),"RX alerts suppressed: %lu",static_cast<unsigned long>(suppressed_alerts));frame.put(8,line);
            if(status.last_tx_attempt){const auto& tx=*status.last_tx_attempt;std::snprintf(line,sizeof(line),"Last TX #%lu: %s",static_cast<unsigned long>(tx.id),frame_delivery(tx.delivery));frame.put(9,line);}
            if(status.last_tx_attempt&&status.last_tx_attempt->delivery==dualmesh::Delivery::uncertain)frame.put(10,"Check destination before sending again");
            break;
    }
    if(status.screen!=Screen::home)frame.put(11,status.screen==Screen::compose?"Save draft shortcut | Saver / Screen off shortcuts":"Saver shortcut: toggle | Screen off: shortcut");
    frame.put(12,"Messaging + message alerts independent of display");return frame;
}
}
