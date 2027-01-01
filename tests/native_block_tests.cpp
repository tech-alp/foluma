#include <catch2/catch_test_macros.hpp>
#include <foluma/block_document.hpp>
#include <foluma/session.hpp>

using namespace foluma;
namespace
{
using Json = nlohmann::json;
const std::string example = R"({
  "format":"foluma.blocks", "version":1, "id":"production",
  "blocks":[
    {"id":"milestone-1","type":"foluma-milestone",
     "properties":{"title":"Verify payment","done":false,"external":{"precise":9007199254740993}}},
    {"id":"scene-2","type":"vendor.graph",
     "properties":{"graph":{"nodes":[{"id":"n1","frames":90}],"edges":[]},"ext":"untouched"}}
  ]
})";
const BlockDocument &model(const Session &session)
{
    return dynamic_cast<const BlockDocument &>(*session.state().model);
}
std::shared_ptr<const Codec> codec()
{
    return std::make_shared<JsonBlockCodec>(BlockValidators{{"foluma-milestone", [](const Json &properties) {
                                                                 return properties.contains("title") &&
                                                                        properties.at("title").is_string() &&
                                                                        properties.contains("done") &&
                                                                        properties.at("done").is_boolean();
                                                             }}});
}
Edit property(std::string id, std::string key, std::string json)
{
    return {"production", std::move(id), "block.property", std::move(json), std::move(key)};
}
} // namespace

TEST_CASE("native blocks retain durable identities and unknown properties with one transaction")
{
    Session session(codec(), example);
    REQUIRE(session.editable());
    CHECK(session.state().source == example);
    CHECK_FALSE(session.dirty());
    REQUIRE(model(session).blocks.size() == 2);
    const auto untouched = model(session).blocks.at(1).properties;
    const auto expected = property("milestone-1", "done", "true");
    REQUIRE(session.execute({expected, property("milestone-1", "title", "\"Ready\"")}, 0));
    CHECK(session.revision() == 1);
    CHECK(model(session).blocks.at(0).id == "milestone-1");
    CHECK(model(session).blocks.at(0).properties.at("done") == true);
    CHECK(model(session).blocks.at(0).properties.at("title") == "Ready");
    CHECK(model(session).blocks.at(0).properties.at("external").at("precise").get<std::uint64_t>() ==
          9007199254740993ULL);
    CHECK(model(session).blocks.at(1).properties == untouched);
    const auto snapshot = session.snapshot();
    REQUIRE_FALSE(session.execute({property("milestone-1", "done", "false")}, 0));
    REQUIRE_FALSE(session.execute(
        {property("milestone-1", "done", "\"wrong type\""), property("scene-2", "ext", "\"must not leak\"")}, 1));
    CHECK(session.snapshot().source == snapshot.source);
    CHECK(session.revision() == 1);
    REQUIRE(session.undo(1));
    CHECK(session.state().source == example);
    CHECK_FALSE(session.dirty());
    REQUIRE(session.redo(2));
    CHECK(session.state().source == snapshot.source);
    const Session reopened(codec(), snapshot.source);
    REQUIRE(reopened.editable());
    CHECK(model(reopened).blocks.at(0).id == "milestone-1");
    CHECK(model(reopened).blocks.at(0).properties == model(session).blocks.at(0).properties);
    CHECK(model(reopened).blocks.at(1).properties == untouched);
    const auto unchanged = session.execute({expected}, 3);
    REQUIRE(unchanged);
    CHECK_FALSE(unchanged.changed);
}

TEST_CASE("native v1 rejects malformed envelopes and invalid known block schemas")
{
    auto parsed = Json::parse(example);
    const auto refuses = [&](const Json &wrong) {
        const Session session(codec(), wrong.dump());
        CHECK_FALSE(session.editable());
        CHECK(session.state().source == wrong.dump());
    };
    SECTION("unknown version")
    {
        parsed["version"] = 2;
        refuses(parsed);
    }
    SECTION("non-integer version")
    {
        parsed["version"] = 1.0;
        refuses(parsed);
    }
    SECTION("duplicate ids")
    {
        parsed["blocks"][1]["id"] = "milestone-1";
        refuses(parsed);
    }
    SECTION("invalid id")
    {
        parsed["blocks"][0]["id"] = "../bad";
        refuses(parsed);
    }
    SECTION("invalid type")
    {
        parsed["blocks"][0]["type"] = "constructor";
        refuses(parsed);
    }
    SECTION("invalid properties")
    {
        parsed["blocks"][0]["properties"] = Json::array();
        refuses(parsed);
    }
    SECTION("invalid domain data")
    {
        parsed["blocks"][0]["properties"]["done"] = 1;
        refuses(parsed);
    }
    SECTION("unknown envelope property")
    {
        parsed["futureRoot"] = 99;
        refuses(parsed);
    }
    SECTION("children unsupported (including self-cycle)")
    {
        parsed["blocks"][0]["children"] = {"milestone-1"};
        refuses(parsed);
    }
    SECTION("duplicate nested keys")
    {
        auto duplicate = example;
        duplicate.replace(duplicate.find("\"done\":false"), 12, "\"done\":false,\"done\":true");
        const Session session(codec(), duplicate);
        CHECK_FALSE(session.editable());
        CHECK(session.state().source == duplicate);
    }
    SECTION("overflowing integer must not silently round")
    {
        auto oversized = example;
        const auto at = oversized.find("9007199254740993");
        REQUIRE(at != std::string::npos);
        oversized.replace(at, 16, "18446744073709551616");
        const Session session(codec(), oversized);
        CHECK_FALSE(session.editable());
        CHECK(session.state().source == oversized);
    }
    SECTION("too deep")
    {
        Json value = 0;
        for (int level = 0; level < 70; ++level) {
            value = Json::array({value});
        }
        parsed["blocks"][1]["properties"]["deep"] = value;
        refuses(parsed);
    }
}
