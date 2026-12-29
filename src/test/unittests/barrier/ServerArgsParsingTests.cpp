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
#include "barrier/ServerArgs.h"
#include "test/mock/barrier/MockArgParser.h"

#include "test/global/gtest.h"

using ::testing::_;
using ::testing::Invoke;
using ::testing::NiceMock;

bool
server_stubParseGenericArgs(int, const char* const*, int&)
{
    return false;
}

bool
server_stubCheckUnexpectedArgs()
{
    return false;
}

TEST(ServerArgsParsingTests, parseServerArgs_addressArg_setBarrierAddress)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(server_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(server_stubCheckUnexpectedArgs));
    ServerArgs serverArgs;
    const int argc = 3;
    const char* kAddressCmd[argc] = { "stub", "--address", "mock_address" };

    argParser.parseServerArgs(serverArgs, argc, kAddressCmd);

    EXPECT_EQ("mock_address", serverArgs.m_barrierAddress);
}

TEST(ServerArgsParsingTests, parseServerArgs_configArg_setConfigFile)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(server_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(server_stubCheckUnexpectedArgs));
    ServerArgs serverArgs;
    const int argc = 3;
    const char* kConfigCmd[argc] = { "stub", "--config", "mock_configFile" };

    argParser.parseServerArgs(serverArgs, argc, kConfigCmd);

    EXPECT_EQ("mock_configFile", serverArgs.m_configFile);
}

TEST(ServerArgsParsingTests, parseServerArgs_enableStdinControl_setsFlag)
{
    NiceMock<MockArgParser> argParser;
    ON_CALL(argParser, parseGenericArgs(_, _, _)).WillByDefault(Invoke(server_stubParseGenericArgs));
    ON_CALL(argParser, checkUnexpectedArgs()).WillByDefault(Invoke(server_stubCheckUnexpectedArgs));
    ServerArgs serverArgs;
    EXPECT_FALSE(serverArgs.m_enableStdinControl);

    const char* cmd[] = { "stub", "--enable-stdin-control" };
    EXPECT_TRUE(argParser.parseServerArgs(serverArgs, 2, cmd));
    EXPECT_TRUE(serverArgs.m_enableStdinControl);
}
