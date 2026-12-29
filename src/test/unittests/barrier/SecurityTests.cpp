/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) Barrier contributors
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

#include "barrier/DragInformation.h"
#include "barrier/DropHelper.h"
#include "io/filesystem.h"
#include "ipc/IpcCommandValidator.h"
#include "net/SecureUtils.h"
#include "test/global/gtest.h"

#include <fstream>

TEST(SecurityTests, DragInfo_RejectsPathTraversalAndMixedSeparators)
{
    DragFileList list;
    // Mixed separators (CVE-2026-100230)
    DragInformation::parseDragInfo(list, 1, "C:\\foo/..\\..\\evil.exe,100,");
    ASSERT_EQ(list.size(), 1u);
    EXPECT_EQ(list[0].getFilename(), "evil.exe");
    EXPECT_EQ(list[0].getFilesize(), 100u);

    // Pure traversal names rejected
    DragInformation::parseDragInfo(list, 3, "..,10,.,20,C:evil.bat,30,");
    EXPECT_TRUE(list.empty());
}

TEST(SecurityTests, DropHelper_BlocksDirectoryEscape)
{
    const auto tmpBase = barrier::fs::temp_directory_path() / "barrier_drop_sec_test";
    const auto dropDir = tmpBase / "drop";
    barrier::fs::remove_all(tmpBase);
    barrier::fs::create_directories(dropDir);

    DragFileList list;
    DragInformation bad;
    String badName = "../escaped.txt";
    bad.setFilename(badName);
    list.push_back(bad);
    String payload = "malicious";
    DropHelper::writeToDir(dropDir.u8string(), list, payload);
    EXPECT_FALSE(barrier::fs::exists(tmpBase / "escaped.txt"));

    DragInformation good;
    String goodName = "safe.txt";
    good.setFilename(goodName);
    list.push_back(good);
    String okPayload = "hello";
    DropHelper::writeToDir(dropDir.u8string(), list, okPayload);
    EXPECT_TRUE(barrier::fs::exists(dropDir / "safe.txt"));

    barrier::fs::remove_all(tmpBase);
}

TEST(SecurityTests, IpcCommandValidator_EnforcesAllowlist)
{
    const barrier::fs::path installDir = "C:/Program Files/Barrier";

    EXPECT_TRUE(barrier::isAllowedDaemonCommand(
        "\"C:\\Program Files\\Barrier\\barriers.exe\" -f --no-tray", installDir));
    EXPECT_TRUE(barrier::isAllowedDaemonCommand(
        "\"C:/Program Files/Barrier/barrierc.exe\" --enable-crypto 10.0.0.1", installDir));

    // NotCVE-2026-0010 exploit attempts must be rejected
    EXPECT_FALSE(barrier::isAllowedDaemonCommand("cmd.exe /c whoami", installDir));
    EXPECT_FALSE(barrier::isAllowedDaemonCommand("C:\\Windows\\System32\\cmd.exe /c calc", installDir));
    EXPECT_FALSE(barrier::isAllowedDaemonCommand(
        "\"C:\\Temp\\barriers.exe\" -f", installDir));
    EXPECT_FALSE(barrier::isAllowedDaemonCommand(
        "\"C:\\Program Files\\Barrier\\..\\Evil\\barriers.exe\"", installDir));
    EXPECT_FALSE(barrier::isAllowedDaemonCommand(
        "\"C:\\Program Files\\Barrier\\barriers.exe\"\ncmd.exe", installDir));
    EXPECT_FALSE(barrier::isAllowedDaemonCommand("", installDir));
}

TEST(SecurityTests, SecureUtils_GenerateSelfSignedCertOpenSSL3)
{
    const auto certPath = barrier::fs::temp_directory_path() / "barrier_test_cert_pr4.pem";
    barrier::fs::remove(certPath);
    ASSERT_NO_THROW(barrier::generate_pem_self_signed_cert(certPath.u8string()));
    EXPECT_TRUE(barrier::fs::exists(certPath));
    barrier::fs::remove(certPath);
}
