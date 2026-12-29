/*
 * barrier -- mouse and keyboard sharing utility
 * Copyright (C) 2026 Barrier contributors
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

#include "platform/PortalRestoreToken.h"

#include "test/global/gtest.h"

#include <sys/stat.h>
#include <unistd.h>
#include <string>

namespace {

barrier::fs::path makeTempTokenPath(const std::string& name)
{
    return barrier::fs::temp_directory_path() /
           ("barrier_restore_token_test_" + std::to_string(::getpid())) /
           name;
}

} // namespace

TEST(PortalRestoreTokenTests, missing_file_returns_empty)
{
    const auto path = makeTempTokenPath("does_not_exist");
    PortalRestoreToken::clear(path);
    EXPECT_EQ("", PortalRestoreToken::load(path));
}

TEST(PortalRestoreTokenTests, save_load_overwrite_and_permissions)
{
    const auto path = makeTempTokenPath("remote_desktop_token");
    PortalRestoreToken::clear(path);

    ASSERT_TRUE(PortalRestoreToken::save(path, "  token-uuid-1234-5678 \n"));
    EXPECT_EQ("token-uuid-1234-5678", PortalRestoreToken::load(path));

    struct stat st{};
    ASSERT_EQ(0, ::stat(path.c_str(), &st));
    EXPECT_EQ(static_cast<mode_t>(0600), st.st_mode & 0777);

    // Atomic overwrite with rotated token
    ASSERT_TRUE(PortalRestoreToken::save(path, "rotated-token-9999"));
    EXPECT_EQ("rotated-token-9999", PortalRestoreToken::load(path));

    // Empty save clears the file
    ASSERT_TRUE(PortalRestoreToken::save(path, "   "));
    EXPECT_EQ("", PortalRestoreToken::load(path));

    std::error_code ec;
    barrier::fs::remove_all(path.parent_path(), ec);
}

TEST(PortalRestoreTokenTests, rejects_control_characters_and_oversized_tokens)
{
    const auto path = makeTempTokenPath("invalid_token");
    PortalRestoreToken::clear(path);

    // Embedded newline / control char should be rejected and not written
    ASSERT_TRUE(PortalRestoreToken::save(path, "abc\ndef"));
    EXPECT_EQ("", PortalRestoreToken::load(path));

    // Oversized token should be rejected
    std::string huge(PortalRestoreToken::kMaxTokenLength + 16, 'a');
    ASSERT_TRUE(PortalRestoreToken::save(path, huge));
    EXPECT_EQ("", PortalRestoreToken::load(path));

    std::error_code ec;
    barrier::fs::remove_all(path.parent_path(), ec);
}

TEST(PortalRestoreTokenTests, distinct_paths_for_client_and_server)
{
    const auto rd = PortalRestoreToken::tokenPath(PortalRestoreToken::Kind::RemoteDesktop);
    const auto ic = PortalRestoreToken::tokenPath(PortalRestoreToken::Kind::InputCapture);
    EXPECT_NE(rd, ic);
    EXPECT_EQ("xdp-remote-desktop-restore-token", rd.filename().string());
    EXPECT_EQ("xdp-input-capture-restore-token", ic.filename().string());
}
