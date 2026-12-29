/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2014-2016 Symless Ltd.
 *
 * This package is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * found in the file LICENSE that should have accompanied this file.
 *
 * This package is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "barrier/ArgParser.h"
#include "barrier/ClientArgs.h"
#include "net/NetworkAddress.h"
#include "net/XSocket.h"
#include "test/mock/barrier/MockArgParser.h"

#include "test/global/gtest.h"

using ::testing::_;
using ::testing::Invoke;
using ::testing::NiceMock;

bool
client_stubParseGenericArgs(int, const char* const*, int&)
{
    return false;
}

bool
client_stubCheckUnexpectedArgs()
{
    return false;
}

TEST(ClientArgsParsingTests, parseClientArgs_yScrollArg_setYScroll)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(client_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(client_stubCheckUnexpectedArgs));
    ClientArgs clientArgs;
    const int argc = 3;
    const char* kYScrollCmd[argc] = { "stub", "--yscroll", "1" };

    argParser.parseClientArgs(clientArgs, argc, kYScrollCmd);

    EXPECT_EQ(1, clientArgs.m_yscroll);
}

TEST(ClientArgsParsingTests, parseClientArgs_addressArg_setBarrierAddress)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(client_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(client_stubCheckUnexpectedArgs));
    ClientArgs clientArgs;
    const int argc = 2;
    const char* kAddressCmd[argc] = { "stub", "mock_address" };

    bool result = argParser.parseClientArgs(clientArgs, argc, kAddressCmd);

    EXPECT_EQ("mock_address", clientArgs.m_barrierAddress);
    EXPECT_EQ(true, result);
}

TEST(ClientArgsParsingTests, parseClientArgs_noAddressArg_returnFalse)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(client_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(client_stubCheckUnexpectedArgs));
    ClientArgs clientArgs;
    const int argc = 1;
    const char* kNoAddressCmd[argc] = { "stub" };

    bool result = argParser.parseClientArgs(clientArgs, argc, kNoAddressCmd);

    EXPECT_FALSE(result);
}

TEST(ClientArgsParsingTests, parseClientArgs_unrecognizedArg_returnFalse)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(client_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(client_stubCheckUnexpectedArgs));
    ClientArgs clientArgs;
    const int argc = 3;
    const char* kUnrecognizedCmd[argc] = { "stub", "mock_arg", "mock_address"};

    bool result = argParser.parseClientArgs(clientArgs, argc, kUnrecognizedCmd);

    EXPECT_FALSE(result);
}

TEST(ClientArgsParsingTests, parseClientArgs_defaultTimeouts)
{
    ClientArgs clientArgs;
    EXPECT_DOUBLE_EQ(5.0, clientArgs.m_connectTimeout);
    EXPECT_DOUBLE_EQ(0.0, clientArgs.m_keepAliveTimeout);
}

TEST(ClientArgsParsingTests, parseClientArgs_validTimeouts_setsValues)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(client_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(client_stubCheckUnexpectedArgs));
    ClientArgs clientArgs;
    const char* cmd[] = {
        "stub", "--connect-timeout", "8.5", "--keepalive-timeout", "20", "192.168.1.10"
    };

    bool result = argParser.parseClientArgs(clientArgs, 6, cmd);

    EXPECT_TRUE(result);
    EXPECT_DOUBLE_EQ(8.5, clientArgs.m_connectTimeout);
    EXPECT_DOUBLE_EQ(20.0, clientArgs.m_keepAliveTimeout);
    EXPECT_EQ("192.168.1.10", clientArgs.m_barrierAddress);
}

TEST(ClientArgsParsingTests, parseClientArgs_invalidTimeouts_returnFalse)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(client_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(client_stubCheckUnexpectedArgs));

    {
        ClientArgs clientArgs;
        const char* cmd[] = { "stub", "--connect-timeout", "0.2", "192.168.1.10" };
        EXPECT_FALSE(argParser.parseClientArgs(clientArgs, 4, cmd));
    }
    {
        ClientArgs clientArgs;
        const char* cmd[] = { "stub", "--keepalive-timeout", "abc", "192.168.1.10" };
        EXPECT_FALSE(argParser.parseClientArgs(clientArgs, 4, cmd));
    }
}

TEST(ClientArgsParsingTests, parseServerAddresses_singleAndMultipleFallbackAddresses)
{
    auto single = NetworkAddress::parseAddressList("192.168.1.10", 24800);
    ASSERT_EQ(1u, single.size());
    EXPECT_EQ("192.168.1.10", single[0].getHostname());
    EXPECT_EQ(24800, single[0].getPort());

    auto multi = NetworkAddress::parseAddressList(
        " 192.168.1.10 , 100.64.0.5:24801 ; [::1]:24802 ; , backup.local ", 24800);
    ASSERT_EQ(4u, multi.size());
    EXPECT_EQ("192.168.1.10", multi[0].getHostname());
    EXPECT_EQ(24800, multi[0].getPort());
    EXPECT_EQ("100.64.0.5", multi[1].getHostname());
    EXPECT_EQ(24801, multi[1].getPort());
    EXPECT_EQ("::1", multi[2].getHostname());
    EXPECT_EQ(24802, multi[2].getPort());
    EXPECT_EQ("backup.local", multi[3].getHostname());
    EXPECT_EQ(24800, multi[3].getPort());
}

TEST(ClientArgsParsingTests, parseServerAddresses_invalidPort_throws)
{
    EXPECT_THROW(
        NetworkAddress::parseAddressList("192.168.1.10:99999, 100.64.0.5", 24800),
        XSocketAddress);
}
