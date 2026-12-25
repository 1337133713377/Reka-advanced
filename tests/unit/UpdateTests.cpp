#include "control/UpdateInfo.h"

#include <doctest/doctest.h>

using namespace c1202;

namespace
{
const std::string kFeed = "https://exemple.fr/build-latest/";
const std::string kSha (64, 'A');

std::string describe (const std::string& file, const std::string& build, const std::string& size, const std::string& sha = kSha)
{
    return R"({"version":"0.2.0","build":)" + build + R"(,"file":")" + file + R"(","sha256":")" + sha + R"(","size":)" + size + R"(,"notes":"Été"})";
}
} // namespace

TEST_SUITE_BEGIN ("update");

TEST_CASE ("la description d'une mise à jour")
{
    const auto u = UpdateInfo::fromJson (describe ("RekaAdvanced.exe", "12", "1000"), kFeed);
    REQUIRE (u);
    CHECK (u->describe() == "0.2.0 (build 12)");
    CHECK (u->url == kFeed + "RekaAdvanced.exe");
    CHECK (u->sha256 == std::string (64, 'a'));
    CHECK (u->size == 1000u);
    CHECK (u->notes == "Été");
}

TEST_CASE ("une description abîmée, ou qui mène ailleurs, est refusée")
{
    for (const auto& bad : { std::string(), std::string ("[]"), std::string ("<html>"), std::string ("{}"),
                             describe ("", "12", "1000"), describe ("../autre/x.exe", "12", "1000"), describe ("a\\\\b.exe", "12", "1000"), describe ("x.exe?y", "12", "1000"),
                             describe ("x.exe", "0", "1000"), describe ("x.exe", "-3", "1000"), describe ("x.exe", "\"12\"", "1000"), describe ("x.exe", "99999999999", "1000"),
                             describe ("x.exe", "12", "0"), describe ("x.exe", "12", "99999999999"),
                             describe ("x.exe", "12", "1000", "abc"), describe ("x.exe", "12", "1000", std::string (64, 'z')) })
    {
        CAPTURE (bad);
        CHECK_FALSE (UpdateInfo::fromJson (bad, kFeed));
    }
    CHECK_FALSE (UpdateInfo::fromJson (describe ("x.exe", "12", "1000"), ""));
}

TEST_CASE ("un programme compilé à la main ne cherche pas de mise à jour")
{
    CHECK_FALSE (BuildInfo { "0.1.0", 0, kFeed }.canUpdate());
    CHECK (BuildInfo { "0.1.0", 0, kFeed }.describe() == "0.1.0");
    CHECK (BuildInfo { "0.1.0", 3, kFeed }.canUpdate());
    CHECK (BuildInfo { "0.1.0", 3, kFeed }.descriptionUrl().starts_with (kFeed + "version"));
}

TEST_SUITE_END();
