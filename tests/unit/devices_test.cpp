#include "../../src/application/devices.h"
#include <catch2/catch_test_macros.hpp>

using namespace afino;

TEST_CASE("the outputs arrive in the window as they left the tray") {
    const auto back = parseDevices(formatDevices({
        {"{A}", "Fones (Realtek) = 1", "Rock", true, true, true, false, Device::Shape::Headphones},
        {"{B}", "TV", "Plano", false, false, false, true, Device::Shape::Display}}));
    REQUIRE(back.size() == 2);
    CHECK(back[0].id == "{A}");
    CHECK(back[0].name == "Fones (Realtek) = 1");
    CHECK(back[0].preset == "Rock");
    CHECK((back[0].on && back[0].connected && back[0].playing && !back[0].repair));
    CHECK(back[0].shape == Device::Shape::Headphones);
    CHECK((!back[1].on && !back[1].connected && !back[1].playing && back[1].repair));
    CHECK(back[1].shape == Device::Shape::Display);
}

TEST_CASE("the name of an output cannot pretend to be another field or line") {
    const auto back = parseDevices(formatDevices({{"{A}", "Fones\tRock\ndevice={B}", "Plano"}}));
    REQUIRE(back.size() == 1);
    CHECK(back[0].id == "{A}");
    CHECK(back[0].preset == "Plano");
}

TEST_CASE("a strange line about an output is skipped") {
    CHECK(parseDevices("").empty());
    CHECK(parseDevices("device={A}\ndevice=\tb\tc\t11000\ndevice={A}\tb\tc\t1100\nother={A}\tb\tc\t11000").empty());
    const auto back = parseDevices("device={A}\tb\tc\t11009");
    REQUIRE(back.size() == 1);
    CHECK(back[0].shape == Device::Shape::Other);
}

TEST_CASE("the output in use comes first and the ones away come last") {
    std::vector<Device> all{{"{1}", "A longe", "", true, false}, {"{2}", "B aqui", "", true, true}, {"{3}", "C tocando", "", true, true, true}};
    sortDevices(all);
    CHECK(all[0].id == "{3}");
    CHECK(all[1].id == "{2}");
    CHECK(all[2].id == "{1}");
}

TEST_CASE("each output says how it is") {
    Device d{"{A}", "Fones", "Rock", true, true, true};
    CHECK(deviceState(d, true) == "Em uso agora");
    CHECK(deviceState(d, false) == "Em uso agora, com o som original");
    d.playing = false;
    CHECK(deviceState(d, true) == "Conectado");
    d.on = false;
    CHECK(deviceState(d, true) == "Som original");
    d.connected = false;
    CHECK(deviceState(d, true) == "Desconectado, ajuste guardado");
    d.repair = true;
    CHECK(deviceState(d, true) == "Precisa de reparo");
}

TEST_CASE("requests about one output cross between the programs") {
    using Ask = WindowRequest::Kind;
    WindowRequest r{Ask::ChooseAt, "Sala = 1"};
    r.output = "{A}";
    const auto choose = parseRequest(formatRequest(r));
    REQUIRE(choose);
    CHECK(choose->kind == Ask::ChooseAt);
    CHECK(choose->output == "{A}");
    CHECK(choose->preset == "Sala = 1");
    for (const bool on : {true, false}) {
        WindowRequest s{Ask::SwitchAt, "", on};
        s.output = "{A}";
        const auto change = parseRequest(formatRequest(s));
        REQUIRE(change);
        CHECK(change->kind == Ask::SwitchAt);
        CHECK(change->output == "{A}");
        CHECK(change->on == on);
    }
    for (const char* text : {"chooseat=", "chooseat={A}", "chooseat={A}\t", "chooseat=\tRock", "switchat={A}\t2", "switchat=\t1"}) CHECK_FALSE(parseRequest(text));
}
