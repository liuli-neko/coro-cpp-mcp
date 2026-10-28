#include <ilias/platform.hpp>
#include <nekoproto/argparser/argparser.hpp>
#include <nekoproto/argparser/error.hpp>
#include <nekoproto/serialization/to_string.hpp>

#include "ccmcp/io/sse_stream.hpp"
#include "ccmcp/io/stdio_stream.hpp"
#include "ccmcp/model/model.hpp"
#include "ccmcp/server/server.hpp"

using namespace nekoproto;
CCMCP_USE_NAMESPACE
struct SSEConfig {
    std::string host;
    int port;
};

struct CommandConfig {
    argparser::ArgCommand<1> stdio;
    SSEConfig sse;
};

template <>
struct nekoproto::Meta<CommandConfig, void> {
    constexpr static auto value =
        Object("stdio",
               makeTags<argparser::arg_help<"Start server with stdio">, argparser::ArgTags{.command = true}>(
                   &CommandConfig::stdio),
               "sse",
               makeTags<argparser::arg_help<"Start server with sse">, argparser::ArgTags{.command = true}>(
                   &CommandConfig::sse));
};

template <>
struct nekoproto::Meta<SSEConfig, void> {
    constexpr static auto value = Object(
        "host",
        makeTags<argparser::arg_default<"127.0.0.1"_cs>, argparser::arg_short_name<'u'>,
                  argparser::arg_help<"Server host">>(&SSEConfig::host),
        "port",
        makeTags<argparser::arg_default<8848>, argparser::arg_short_name<'p'>, argparser::arg_help<"Server port">,
                  argparser::ArgTags{.range_min = 0, .range_max = 65535}>(&SSEConfig::port));
};

struct TowParams {
    double a;
    double b;
};
struct EchoParams {
    std::string message;
};

struct HelloParams {
    std::string name;
    std::string greeting;
};
// {"method":"initialize","params":{"protocolVersion":"2024-11-05","capabilities":{},"clientInfo":{"name":"Cline","version":"3.13.1"}},"jsonrpc":"2.0","id":0}
// {"method":"notifications/initialized","jsonrpc":"2.0"}
// {"method": "tools/list", "jsonrpc": "2.0", "id": 1}
// {"method": "tools/call", "params": {"name": "add", "arguments": {"a": 13, "b": 22}}, "jsonrpc": "2.0", "id": 2}
// {"method": "tools/call", "params": {"name": "mult", "arguments": {"a": 15, "b": 42}}, "jsonrpc": "2.0", "id": 3}
// {"method": "tools/call", "params": {"name": "div", "arguments": {"a": 16, "b": 22}}, "jsonrpc": "2.0", "id": 4}
// {"method": "tools/call", "params": {"name": "div", "arguments": {"a": 1, "b": 0}}, "jsonrpc": "2.0", "id": 5}
// {"method": "tools/call", "params": {"name": "list_emoji_categories", "arguments": {}}, "jsonrpc": "2.0", "id": 5}
struct MCPTools {
    ToolFunction<double(TowParams), "add"> add{"sum of two numbers"};
    ToolFunction<double(TowParams), "mult"> mult{"product of two numbers"};
    ToolFunction<double(TowParams), "div"> div{"quotient of two numbers"};
    ToolFunction<double(TowParams), "sub"> sub{"difference of two numbers"};
    ToolFunction<std::string(EchoParams), "echo"> echo{"echo string"};
    ToolFunction<std::string(HelloParams), "hello_unicode"> hello_unicode{
        "🌟 A tool that uses various Unicode characters in its description: "
        "á é í ó ú ñ 漢字 🎉"};
};

int ilias_main([[maybe_unused]] int argc, [[maybe_unused]] char* argv[]) {
#if defined(_WIN32)
    ::SetConsoleCP(65001);
    ::SetConsoleOutputCP(65001);
    std::setlocale(LC_ALL, ".utf-8");

#if 0
    // For debugging...
    while (!::IsDebuggerPresent()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
#endif

#endif

    NEKO_LOG_SET_LEVEL(NEKO_LOG_LEVEL_TRACE);
    NEKO_LOG_SET_LEVEL(NEKO_LOG_LEVEL_DEBUG);
    NEKO_LOG_EXCLUDE("JsonSerializer");
    ilias::PlatformContext platform;
    McpServer<MCPTools> server(platform);
    server.setInstructions("This is a test server");
    server.setCapabilities(ToolsCapability{});
    server->add.paramsDescription = {{"a", "first number"}, {"b", "second number"}};
    server->add                   = [](TowParams params) { return params.a + params.b; };
    server->mult                  = [](TowParams params) { return params.a * params.b; };
    server->div                   = [](TowParams params) { return params.a / params.b; };
    server->sub                   = [](TowParams params) { return params.a - params.b; };
    server->echo                  = [](EchoParams params) { return params.message; };
    server->hello_unicode         = [](HelloParams params) { return params.greeting + " " + params.name; };
    server.registerToolFunction("list_emoji_categories", std::function([]() {
                                    std::vector<std::string> categories = {
                                        "😀 Smileys & Emotion", "👋 People & Body", "🐶 Animals & Nature",
                                        "🍎 Food & Drink",      "⚽ Activities",    "🌍 Travel & Places",
                                        "💡 Objects",           "❤️ Symbols",        "🚩 Flags"};
                                    return categories;
                                }),
                                "🎨 Tool that returns a list of emoji categories");
    server.registerToolFunction("list_emoji").setDescription("Tool that returns a list of text emojis") = []() {
        std::vector<std::string> emojis = {"~_~", ":-)", ":(",  ":-X", ":-Z", ":-Q", ":-T", ":-B",
                                           ":-3", ":-|", ":-*", ":-$", ":-!", ":-@", ":-$", ":-#",
                                           ":-&", ":-^", ":-(", ":-P", ":-D", ":-O", ":-S", ":-/"};
        return emojis;
    };

    auto mdatas = server.server().methodDatas();
    for (auto& md : mdatas) {
        printf("%s\n", std::format("{}({}): {}\n", md.name, md.signature, md.description).c_str());
    }

    // TODO: add server code here
    argparser::ArgParserConfig config;
    config.programName = argc > 0 ? argv[0] : "emoji_server";
    config.description = "A server that returns emojis";
    config.version     = "1.0.0";
    config.usage       = "emoji_server [options]";
    auto ret           = argparser::parser<CommandConfig>(argc, argv, config);
    if (!ret) {
        if (ret.error() == make_error_code(argparser::ArgParserError::HelpRequested)) {
            printf("%s\n", argparser::formatHelp<CommandConfig>(argc, argv, config).c_str());
            co_return 0;
        } else if (ret.error() == make_error_code(argparser::ArgParserError::VersionRequested)) {
            printf("%s\n", argparser::formatVersion(config).c_str());
            co_return 0;
        } else {
            printf("%s\n", ret.error().message().c_str());
        }
        co_return 1;
    }
    if (ret.value().index() == 0) {
        StdioStream stdio;
        co_await stdio.start();
        server.addTransport(std::move(stdio));
    } else if (ret.value().index() == 1) {
        auto config   = std::get<SSEConfig>(ret.value());
        auto listener = co_await ilias::TcpListener::bind(std::format("{}:{}", config.host, config.port));
        if (!listener) {
            co_return -1;
        }
        SseListener sse(std::move(*listener));
        while (1) {
            if (auto ret = co_await sse.accept(); ret) {
                server.addTransport(std::move(*ret));
            } else {
                break;
            }
        }
    }
    co_await server.wait();

    co_return 0;
}