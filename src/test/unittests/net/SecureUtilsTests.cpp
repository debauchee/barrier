/*
    barrier -- mouse and keyboard sharing utility
    Copyright (C) 2021 Barrier contributors

    This package is free software; you can redistribute it and/or
    modify it under the terms of the GNU General Public License
    found in the file LICENSE that should have accompanied this file.

    This package is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "net/SecureUtils.h"
#include "io/filesystem.h"

#include "test/global/gtest.h"
#include "test/global/TestUtils.h"

#include <openssl/pem.h>
#include <openssl/x509.h>
#include <cstdio>
#if !SYSAPI_WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace barrier {

TEST(SecureUtilsTest, FormatSslFingerprintHexWithSeparators)
{
    auto fingerprint = generate_pseudo_random_bytes(0, 32);
    ASSERT_EQ(format_ssl_fingerprint(fingerprint, true),
              "28:FD:0A:98:8A:0E:A1:6C:D7:E8:6C:A7:EE:58:41:71:"
              "CA:B2:8E:49:25:94:90:25:26:05:8D:AF:63:ED:2E:30");
}

TEST(SecureUtilsTest, CreateFingerprintRandomArt)
{
    ASSERT_EQ(create_fingerprint_randomart(generate_pseudo_random_bytes(0, 32)),
              "+-----------------+\n"
              "|*X+. .           |\n"
              "|*oo +            |\n"
              "| + =             |\n"
              "|  B  . .         |\n"
              "|.+... o S        |\n"
              "|E+ ++. .         |\n"
              "|B*++..  .        |\n"
              "|+o*o o .         |\n"
              "|+o*Bo .          |\n"
              "+-----------------+");
    ASSERT_EQ(create_fingerprint_randomart(generate_pseudo_random_bytes(1, 32)),
              "+-----------------+\n"
              "|  .oo+ .    .B=. |\n"
              "| .o.+ . o   o.=  |\n"
              "|o..+.. o . E *   |\n"
              "|oo..+ .   * *    |\n"
              "|B o.....S. o .   |\n"
              "|+=o.....         |\n"
              "| + + .           |\n"
              "|o. ..            |\n"
              "|..o..            |\n"
              "+-----------------+");
    ASSERT_EQ(create_fingerprint_randomart(generate_pseudo_random_bytes(2, 32)),
              "+-----------------+\n"
              "|    ...     .o.o.|\n"
              "|     o       .=.E|\n"
              "|    . + o   ...+.|\n"
              "|     * o = o ... |\n"
              "|    * + S & .    |\n"
              "|     = + % @     |\n"
              "|    . . = X o    |\n"
              "|     . . O .     |\n"
              "|        . +      |\n"
              "+-----------------+");
}

TEST(SecureUtilsTest, GeneratePemSelfSignedCertPermissionsAndSerial)
{
    std::error_code ec;
    auto tmp_dir = barrier::fs::temp_directory_path() /
                   ("barrier_cert_test_" + std::to_string(reinterpret_cast<uintptr_t>(&ec)));
    barrier::fs::create_directories(tmp_dir, ec);
    ASSERT_FALSE(ec);

    auto cert1_path = tmp_dir / "cert1.pem";
    auto cert2_path = tmp_dir / "cert2.pem";

    generate_pem_self_signed_cert(cert1_path.u8string());
    generate_pem_self_signed_cert(cert2_path.u8string());

#if !SYSAPI_WIN32
    struct stat st {};
    ASSERT_EQ(::stat(cert1_path.u8string().c_str(), &st), 0);
    EXPECT_EQ(st.st_mode & 0777, 0600);
#endif

    auto fp1 = get_pem_file_cert_fingerprint(cert1_path.u8string(), FingerprintType::SHA256);
    auto fp2 = get_pem_file_cert_fingerprint(cert2_path.u8string(), FingerprintType::SHA256);
    EXPECT_TRUE(fp1.valid());
    EXPECT_TRUE(fp2.valid());
    EXPECT_NE(fp1.data, fp2.data);

    auto read_serial = [](const std::string& p) -> std::string {
        FILE* f = std::fopen(p.c_str(), "r");
        if (!f) return {};
        X509* c = PEM_read_X509(f, nullptr, nullptr, nullptr);
        std::fclose(f);
        if (!c) return {};
        BIGNUM* bn = ASN1_INTEGER_to_BN(X509_get_serialNumber(c), nullptr);
        char* hex = bn ? BN_bn2hex(bn) : nullptr;
        std::string res = hex ? hex : "";
        OPENSSL_free(hex);
        BN_free(bn);
        X509_free(c);
        return res;
    };

    auto s1 = read_serial(cert1_path.u8string());
    auto s2 = read_serial(cert2_path.u8string());
    EXPECT_FALSE(s1.empty());
    EXPECT_FALSE(s2.empty());
    EXPECT_NE(s1, s2);

    barrier::fs::remove_all(tmp_dir, ec);
}

} // namespace barrier
