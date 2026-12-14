#include "domain/cf_integrations.hpp"

#include "domain/say.hpp"
#include <string>
#include <vector>

// CF fork: the rows of Settings > CF Integrations, from GET /api/cf. Follows the approved
// mockups (lg-tv-launcher/mockups/cf-integrations-*.png): four tabs, Ring working, the others
// read-only or placeholders for now.
namespace nativetv {
namespace {

using Rows = std::vector<MenuRow>;

Json vars(const char *name, const std::string &value) {
    Json result = Json::object();
    result.set(name, Json::text(value));
    return result;
}
void page(Rows &rows, const std::string &title) {
    MenuRow marker;
    marker.heading = true;
    marker.page = title;
    rows.push_back(marker);
}
void head(Rows &rows, const std::string &title) {
    MenuRow row;
    row.label = title;
    row.heading = true;
    rows.push_back(row);
}
MenuRow &row(Rows &rows, const std::string &label, const std::string &value = "",
             const Command &command = Command(), const std::string &hint = "", int state = -1) {
    MenuRow item;
    item.label = label;
    item.value = value;
    item.hint = hint;
    item.command = command;
    item.state = state;
    rows.push_back(item);
    return rows.back();
}
std::string onOff(bool value) {
    return value ? say::msg("common.on", "On") : say::msg("common.off", "Off");
}
std::string seconds(int value) {
    return say::msg("cf.seconds", "{n} s", vars("n", std::to_string(value)));
}
Command set(const std::string &key, const Json &value) {
    Json body = Json::object();
    body.set("key", Json::text(key));
    body.set("value", value);
    return post(Operation::SetCfIntegrations, body);
}
std::string running(const Json &flag) {
    return flag.boolean() ? say::msg("cf.running", "Running")
                          : say::msg("cf.notAnswering", "Not answering");
}

void ring(Rows &rows, const Json &data) {
    const Json ring = data["ring"];
    const bool enabled = ring["popupEnabled"].boolean(true);
    const int debounce = static_cast<int>(ring["debounceSeconds"].number(30));
    page(rows, say::msg("cf.tab.ring", "Ring Doorbell"));
    row(rows, say::msg("cf.ring.popup", "Doorbell pop-up"), onOff(enabled),
        set("ring.popupEnabled", Json::flag(!enabled)),
        say::msg("cf.ring.popup.desc",
                 "Shows the front-door camera in the corner when someone rings. It never turns "
                 "the TV on, and only appears while the TV is awake."),
        enabled ? 1 : 0)
        .reverse = set("ring.popupEnabled", Json::flag(enabled));
    row(rows, say::msg("cf.ring.size", "Pop-up size"),
        say::msg("cf.ring.size.large", "Large  768 \xc3\x97 432"), Command(),
        say::msg("cf.ring.size.desc",
                 "The card in the corner, 768 by 432 pixels. Live picture 1280 "
                 "pixels wide at 10 frames a second; it closes itself after 25 s."));
    const char *const corners[] = {"bottom-right", "bottom-left", "top-right", "top-left"};
    const std::string cornerNames[] = {
        say::msg("cf.ring.corner.br", "Bottom right"), say::msg("cf.ring.corner.bl", "Bottom left"),
        say::msg("cf.ring.corner.tr", "Top right"), say::msg("cf.ring.corner.tl", "Top left")};
    const std::string corner = ring["corner"].string("bottom-right");
    int cornerIndex = 0;
    for (int i = 0; i < 4; ++i)
        if (corner == corners[i]) cornerIndex = i;
    MenuRow &cornerRow = row(rows, say::msg("cf.ring.corner", "Pop-up corner"), cornerNames[cornerIndex],
                             Command(),
                             say::msg("cf.ring.corner.desc",
                                      "Which corner of the screen the pop-up appears in, 24 pixels "
                                      "from the edges. The doorbell notifier passes it to the pop-up "
                                      "at each ring."));
    for (int i = 0; i < 4; ++i)
        cornerRow.choices.push_back({cornerNames[i], set("ring.corner", Json::text(corners[i]))});
    cornerRow.command = set("ring.corner", Json::text(corners[(cornerIndex + 1) % 4]));
    MenuRow &repeat = row(rows, say::msg("cf.ring.debounce", "Ignore repeat rings for"),
                          seconds(debounce), Command(),
                          say::msg("cf.ring.debounce.desc",
                                   "A second press within this time does not show the pop-up "
                                   "again. The doorbell notifier reads it at each ring."));
    const int choices[] = {10, 15, 30, 60, 120};
    int index = 2;
    for (int i = 0; i < 5; ++i)
        if (choices[i] == debounce) index = i;
    for (int choice : choices)
        repeat.choices.push_back({seconds(choice), set("ring.debounceSeconds", Json::numeric(choice))});
    repeat.command = set("ring.debounceSeconds", Json::numeric(choices[(index + 1) % 5]));
    row(rows, say::msg("cf.ring.relay", "Camera relay (go2rtc)"), running(ring["relay"]["running"]),
        Command(),
        say::msg("cf.ring.relay.desc",
                 "The relay on mxlinux that sends the door camera to the TV (port 1985)."));
    row(rows, say::msg("cf.ring.notifier", "Doorbell notifier"),
        say::msg("cf.ring.notifier.value", "On mxlinux"), Command(),
        say::msg("cf.ring.notifier.desc",
                 "Watches for doorbell presses on mxlinux and opens the pop-up, only while the "
                 "TV is on. It picks up these settings at each ring."));
}

void picker(Rows &rows) {
    page(rows, say::msg("cf.tab.picker", "Streaming Picker"));
    row(rows, say::msg("cf.picker.manage", "Manage apps"), "", Command(),
        say::msg("cf.picker.manage.desc",
                 "Choose what the LG Channels button shows. Add, remove and re-order in the "
                 "picker itself: hold OK on a tile. Changing it from here is coming soon."));
    row(rows, say::msg("cf.picker.button", "LG Channels button"),
        say::msg("cf.picker.button.value", "Opens the picker"), Command(),
        say::msg("cf.picker.button.desc", "Set through the helper on the TV (lginputhook)."));
}

void buttons(Rows &rows, const Json &data) {
    page(rows, say::msg("cf.tab.buttons", "Button Mappings"));
    head(rows, say::msg("cf.buttons.note",
                        "Some buttons run through a small helper on the TV (lginputhook), "
                        "because Native Tv cannot map them."));
    for (const Json &entry : data["buttons"].items()) {
        const std::string via = entry["via"].string();
        row(rows, say::msg("cf.buttons.button", "{name} button", vars("name", entry["button"].string())),
            entry["targetName"].string() + "  \xc2\xb7  " + via, Command(),
            via == "lginputhook"
                ? say::msg("cf.buttons.helper",
                           "Opens {target}. Native Tv cannot take over this button, so the "
                           "helper does.",
                           vars("target", entry["targetName"].string()))
                : say::msg("cf.buttons.native", "Opens {target}, mapped in Native Tv.",
                           vars("target", entry["targetName"].string())));
    }
}

void govee(Rows &rows) {
    page(rows, say::msg("cf.tab.govee", "Govee Lights"));
    row(rows, say::msg("cf.tab.govee", "Govee Lights"), say::msg("cf.comingSoon", "Coming soon"),
        Command(),
        say::msg("cf.govee.desc", "Lights on the home network, switched from here. Not built yet."));
}

} // namespace

void cfIntegrationRows(std::vector<MenuRow> &rows, const Json &data) {
    ring(rows, data);
    picker(rows);
    buttons(rows, data);
    govee(rows);
}

} // namespace nativetv
