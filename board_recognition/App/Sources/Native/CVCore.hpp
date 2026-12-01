#pragma once
#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/features2d.hpp>
#include <opencv2/calib3d.hpp>
#include <string>
#include <vector>

namespace boardcv {
constexpr int Size = 1100;
struct Profile { std::string name; std::vector<cv::Vec3d> hsv; std::vector<cv::Vec<double,5>> appearance; };
struct GlyphTemplate { int number; cv::Mat glyph; };
struct Tile {
    std::string id, terrain, numberStatus = "not_detected";
    int row = 0, col = 0, number = 0, candidate = 0;
    cv::Point2f center;
    std::vector<cv::Point> polygon;
    double terrainScore = 0, numberScore = 0, margin = 0;
    cv::Vec3d hsv{0, 0, 0};
    int sampledPixels = 0;
    int pipCount = 0;
    cv::Vec<double,5> appearance{0,0,0,0,0};
    bool token = false, occlusion = false;
    cv::Mat tokenCrop;
};
struct Result {
    std::vector<Tile> tiles;
    cv::Mat warped, overlay, sampling, homography;
    std::string mode, warning;
    double residual = 0;
    int verifiedHexes = 0;
    int frameRotation = 0;
    bool harborRegionsComplete = false;
    bool frameClipped = false;
};
std::vector<Tile> grid();
std::vector<cv::Point2f> outerVertices();
cv::Mat normalizeGlyph(const cv::Mat &binary);
Result calibrate(const cv::Mat &image, const cv::Mat &reference,
                 const std::vector<cv::Point2f> &manual, const cv::Mat &frameReference = cv::Mat());
Result recognize(const cv::Mat &image, const cv::Mat &reference,
                 const std::vector<cv::Point2f> &manual,
                 const std::vector<Profile> &profiles, const cv::Vec3d &scales,
                 const std::vector<GlyphTemplate> &templates, const cv::Mat &frameReference = cv::Mat());
}
