#include "model/georef.h"

#include <gtest/gtest.h>

TEST(Georef, SixNauticalMilesEastAndWestNearTheEquator) {
  for (double latitude : {-0.001, -1e-8, 0., 1e-8, 0.001}) {
    for (double bearing : {90., -90., 270.}) {
      SCOPED_TRACE(::testing::Message() << latitude << ", " << bearing);
      double end_latitude, end_longitude;
      ll_gc_ll(latitude, 0., bearing, 6., &end_latitude, &end_longitude);
      EXPECT_NEAR(end_latitude, latitude, 1e-7);
      EXPECT_NEAR(end_longitude, bearing == 90. ? 0.0998208 : -0.0998208,
                  1e-7);
    }
  }
}

TEST(Georef, CrossesTheDateLineEastAndWestOnTheEquator) {
  for (double direction : {1., -1.}) {
    SCOPED_TRACE(direction);
    double end_latitude, end_longitude;
    ll_gc_ll(0., direction * 179.95, direction * 90., 6., &end_latitude,
             &end_longitude);
    EXPECT_NEAR(end_latitude, 0., 1e-7);
    EXPECT_NEAR(end_longitude, -direction * 179.9501792, 1e-7);
  }
}
