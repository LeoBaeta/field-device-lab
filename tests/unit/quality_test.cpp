#include "field_device/quality.hpp"

#include <gtest/gtest.h>

#include <vector>

namespace field_device {
namespace {

std::vector<QualityReason> listed(const QualityReasons& reasons)
{
    return {reasons.begin(), reasons.end()};
}

TEST(QualityReasons, StartsEmpty)
{
    const QualityReasons reasons;

    EXPECT_TRUE(reasons.empty());
    EXPECT_FALSE(reasons.contains(QualityReason::unknown));
    EXPECT_TRUE(listed(reasons).empty());
}

TEST(QualityReasons, ContainsWhatWasAdded)
{
    QualityReasons reasons;
    reasons.add(QualityReason::sensor_fault);

    EXPECT_FALSE(reasons.empty());
    EXPECT_TRUE(reasons.contains(QualityReason::sensor_fault));
    EXPECT_FALSE(reasons.contains(QualityReason::estimated));
}

TEST(QualityReasons, KeepsEachReasonOnce)
{
    QualityReasons reasons;
    reasons.add(QualityReason::estimated);
    reasons.add(QualityReason::estimated);

    EXPECT_EQ(listed(reasons), std::vector{QualityReason::estimated});
}

TEST(QualityReasons, IteratesInVocabularyOrderWhateverTheInsertionOrder)
{
    const QualityReasons reasons{
        QualityReason::unknown, QualityReason::substituted, QualityReason::out_of_physical_range};

    EXPECT_EQ(
        listed(reasons),
        (std::vector{
            QualityReason::out_of_physical_range,
            QualityReason::substituted,
            QualityReason::unknown}));
}

TEST(QualityReasons, CanHoldTheWholeVocabulary)
{
    const QualityReasons reasons{
        QualityReason::out_of_physical_range,
        QualityReason::sensor_fault,
        QualityReason::calculation_failed,
        QualityReason::insufficient_samples,
        QualityReason::estimated,
        QualityReason::substituted,
        QualityReason::source_stale,
        QualityReason::configuration_error,
        QualityReason::overflow,
        QualityReason::unknown,
    };

    EXPECT_EQ(listed(reasons).size(), 10U);
}

TEST(Qualified, DefaultsToUnavailableWithoutReasons)
{
    const Qualified<double> value;

    EXPECT_FALSE(value.value.has_value());
    EXPECT_EQ(value.usability, Usability::unavailable);
    EXPECT_TRUE(value.reasons.empty());
}

}  // namespace
}  // namespace field_device
