#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <format>
#include <iostream>
#include <print>
#include <random>
#include <string>
#include <utility>

#include <sys/socket.h>
#include <sys/types.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <unistd.h>

namespace
{
    void LogFormattingError(const std::format_error& e)
    {
        std::cerr << "Formatting error: " << e.what() << '\n';
    }

    template<typename... Args>
    void LogMessage(std::format_string<Args...> _fmt, Args&&... _args)
    {
        try
        {
            std::print(_fmt, std::forward<Args>(_args)...);
        }
        catch (std::format_error& e)
        {
            LogFormattingError(e);
        }
    }

    template<typename... Args>
    void LogError(std::format_string<Args...> _fmt, Args&&... _args)
    {
        try
        {
            std::print(std::cerr, _fmt, std::forward<Args>(_args)...);
        }
        catch (std::format_error& e)
        {
            LogFormattingError(e);
        }
    }

    struct Command
    {
        std::string command;
        std::size_t splitIndex{};
        int noOfCommands{};
        bool split{};
    };

    // 1_000_000
    constexpr int NO_OF_COMMANDS = 1000000;
    constexpr int COMBINED_COMMAND = 70;
    constexpr int COMBINED_SPLIT_COMMAND = 35;
    constexpr int MAX_WORDS = 10;
    constexpr int RANDOM_NUMBER_MIN = 10;
    constexpr int RANDOM_NUMBER_MAX = 100;
    constexpr int MAX_PERCENTAGE = 99;

    // NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
    int commandsExecuted{};

    struct Words
    {
        std::array<std::string, 4> commands { "GET ", "SET ", "INC ", "DEL " };
        std::array<std::string, 4> entity { "Car", "Ship", "Airplane", "Bicycle" };
    };

    struct RNG
    {
        std::random_device rd;
        std::mt19937 gen{rd()};
        std::uniform_int_distribution<> commandDist{0, 3};
        std::uniform_int_distribution<> entityDist{0, 3};
        std::uniform_int_distribution<> percentageDist{0, MAX_PERCENTAGE};
        std::uniform_int_distribution<> wordsDist{2, MAX_WORDS};
    };

    std::string GetSingleCommand(RNG& rng, const Words& words)
    {
        const int randomCommand = rng.commandDist(rng.gen); // 0, 1, or 2
        const int randomEntity = rng.entityDist(rng.gen); // 0, 1, 2, or 3

        std::string returnCommand = words.commands.at(randomCommand) + words.entity.at(randomEntity);
        if (randomCommand == 1)
        {
            std::uniform_int_distribution valueDist(RANDOM_NUMBER_MIN, RANDOM_NUMBER_MAX);
            returnCommand += ' ';
            returnCommand += std::to_string(valueDist(rng.gen));
        }

        returnCommand += '\n';

        return returnCommand;
    }

    bool IsValidSplit(const std::string& command, const std::size_t pos)
    {
        return command.at(pos - 1) != '\n' &&
               command.at(pos) != '\n';
    }

    Command GetCommand(RNG& rng, const Words& words)
    {
        const int commandType = rng.percentageDist(rng.gen);
        if (commandType > COMBINED_COMMAND)
        {
            // Combined command
            const int noOfWords = rng.wordsDist(rng.gen);
            std::string returnCommand{};
            for (int i{0}; i < noOfWords; ++i)
                returnCommand += GetSingleCommand(rng, words);

            commandsExecuted += noOfWords;
            return Command{ .command = std::move(returnCommand), .noOfCommands = noOfWords };
        }

        if (commandType > COMBINED_SPLIT_COMMAND)
        {
            // Also combined command, but splited in two (cannot be splited on \n character)
            const int noOfWords = rng.wordsDist(rng.gen);
            std::string returnCommand{};
            for (int i{0}; i < noOfWords; ++i)
                returnCommand += GetSingleCommand(rng, words);

            commandsExecuted += noOfWords;

            std::uniform_int_distribution<std::size_t> splitDist(2, returnCommand.size() - 2);
            std::size_t splitPos = splitDist(rng.gen);
            while (!IsValidSplit(returnCommand, splitPos))
                ++splitPos;

            return Command
            {
                .command = std::move(returnCommand),
                .splitIndex = splitPos,
                .noOfCommands = noOfWords,
                .split = true,
            };
        }

        ++commandsExecuted;
        return Command{ .command = GetSingleCommand(rng, words), .noOfCommands = 1 };
    }

    int Send(const int fd, const void* buf, size_t commandSize, const int flags)
    {
        const ssize_t sendRes = send(fd, buf, commandSize, flags);
        if (sendRes < 0)
        {
#ifdef LOGS
            std::perror("send");
#endif
            close(fd);
            return -1;
        }
        if (std::cmp_less(sendRes, commandSize))
        {
#ifdef LOGS
            LogError("send: partial write, sent {} of {} bytes\n", sendRes, commandSize);
#endif
            close(fd);
            return -1;
        }

        return 0;
    }
}

int main()
{
    const int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0)
    {
#ifdef LOGS
        std::perror("socket");
#endif
        return -1;
    }

    int enable = 1;
    const int socketOptionRes = setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enable, sizeof(enable));
    if (socketOptionRes < 0)
    {
        std::perror("setsockopt");
        close(fd);
        return -1;
    }

    sockaddr_in address{};
    constexpr uint16_t port = 60000;
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const int connectRes = connect(fd, reinterpret_cast<sockaddr*>(&address), sizeof(address));
    if (connectRes < 0)
    {
#ifdef LOGS
        std::perror("connect");
#endif
        close(fd);
        return -1;
    }

    RNG rng{};
    const Words words{};

    for (int i{0}; i < NO_OF_COMMANDS; ++i)
    {
        const auto command = GetCommand(rng, words);
#ifdef LOGS
        LogMessage("{}", command.command);
#endif

        if (!command.split)
        {
            const size_t commandSize = command.command.size();
            const int sendRes = Send(fd, command.command.data(), commandSize, MSG_NOSIGNAL);
            if (sendRes < 0)
                return -1;
        }
        else
        {
            auto commandPart1 = command.command.subview(0, command.splitIndex);
            auto commandPart2 = command.command.subview(command.splitIndex);
            size_t commandSize = commandPart1.size();
            int sendRes = Send(fd, commandPart1.data(), commandSize, MSG_NOSIGNAL);
            if (sendRes < 0)
                return -1;

            commandSize = commandPart2.size();
            sendRes = Send(fd, commandPart2.data(), commandSize, MSG_NOSIGNAL);
            if (sendRes < 0)
                return -1;
        }

        std::ptrdiff_t noOfNewChar{};
        while (true)
        {
            constexpr std::size_t bufferSize {256};
            std::string buffer{};
            buffer.resize(bufferSize);
            const ssize_t recvRes = recv(fd, buffer.data(), buffer.size(), 0);
            if (recvRes <= 0)
            {
#ifdef LOGS
                std::perror("recv");
#endif
                close(fd);
                return -1;
            }

#ifdef LOGS
            LogMessage("{}", buffer);
#endif

            noOfNewChar += std::count(buffer.begin(), buffer.begin() + recvRes, '\n');
            if (noOfNewChar == command.noOfCommands)
                break;
        }
    }

    close(fd);

    LogMessage("Commands executed: {}", commandsExecuted);

    return 0;
}
