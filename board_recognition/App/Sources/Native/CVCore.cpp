#include "CVCore.hpp"
#include <algorithm>
#include <cmath>
#include <numeric>
#include <set>
#include <map>
#include <stdexcept>

namespace boardcv {
using namespace cv;
using std::vector;
// Round coordinates to the nearest even integer to match NumPy rasterization.
static int roundEven(double value) { return static_cast<int>(std::nearbyint(value)); }
// Interpolate a sorted sample quantile for robust lighting and texture statistics.
static double quantile(vector<double> values, double q) {
    if (values.empty()) return 0;
    std::sort(values.begin(), values.end());
    double position = q * (values.size() - 1);
    size_t lo = static_cast<size_t>(position), hi = std::min(lo + 1, values.size() - 1);
    return values[lo] + (values[hi] - values[lo]) * (position - lo);
}
// Return the six clockwise sea-frame anchors in the canonical 1100-pixel image.
vector<Point2f> outerVertices() {
    vector<Point2f> vertices;
    for (double degree : {240., 300., 0., 60., 120., 180.}) {
        double angle = degree * CV_PI / 180;
        vertices.emplace_back(550 + 500 * cos(angle), 550 + 500 * sin(angle));
    }
    return vertices;
}
// Construct the fixed 3-4-5-4-3 grid, zero-based IDs, centers, and hex polygons.
vector<Tile> grid() {
    vector<Tile> tiles;
    int rows[] = {3, 4, 5, 4, 3};
    for (int r = 0; r < 5; ++r) for (int c = 0; c < rows[r]; ++c) {
        Tile t; t.row = r; t.col = c;
        t.id = "r" + std::to_string(r) + "c" + std::to_string(c);
        t.center = Point2f(550 + (c - (rows[r] - 1) / 2.) * sqrt(3.) * 90, 550 + (r - 2) * 135);
        for (int k = 0; k < 6; ++k) {
            double angle = (k * 60 - 90) * CV_PI / 180;
            t.polygon.emplace_back(roundEven(t.center.x + 90 * cos(angle)), roundEven(t.center.y + 90 * sin(angle)));
        }
        tiles.push_back(t);
    }
    return tiles;
}
// Reject singular, horizon-crossing, off-image, or implausibly small board transforms.
static void validateTransform(const Mat &H, const Mat &image) {
    if (H.empty() || !checkRange(H) || std::abs(determinant(H)) < 1e-10)
        throw std::runtime_error("The selected corners do not define a valid homography.");
    Mat inverse = H.inv();
    vector<Point2f> points, projected;
    double minimum = 1e30, maximum = -1e30;
    for (auto &t : grid()) {
        points.push_back(t.center);
        double w = inverse.at<double>(2, 0) * t.center.x + inverse.at<double>(2, 1) * t.center.y + inverse.at<double>(2, 2);
        minimum = std::min(minimum, w); maximum = std::max(maximum, w);
    }
    if (minimum * maximum <= 0) throw std::runtime_error("Homography crosses the board horizon. Adjust the corners.");
    perspectiveTransform(points, projected, H.inv());
    for (auto p : projected) if (p.x < 0 || p.y < 0 || p.x >= image.cols || p.y >= image.rows)
        throw std::runtime_error("Please provide a complete image. Some land hexes are cropped out.");
    vector<Point2f> hull; convexHull(projected, hull);
    if (contourArea(hull) < 0.03 * image.total()) throw std::runtime_error("The board is too small in this photo.");
}
// Fit a homography from six ordered outer corners and reject inconsistent geometry.
static Mat fit(const vector<Point2f> &source, double &rms) {
    if (source.size() != 6) throw std::runtime_error("Select exactly six sea-frame corners in clockwise order.");
    vector<Point2f> hull; convexHull(source, hull);
    if (hull.size() != 6 || contourArea(hull) < 10 || !isContourConvex(source))
        throw std::runtime_error("Corners must form a convex hexagon without duplicates or crossed edges.");
    auto target = outerVertices();
    if (contourArea(source, true) * contourArea(target, true) <= 0)
        throw std::runtime_error("Select the corners clockwise, starting at the physical top-left anchor.");
    Mat H = findHomography(source, target, 0);
    if (H.empty() || !checkRange(H)) throw std::runtime_error("Could not fit the board corners.");
    vector<Point2f> projected; perspectiveTransform(source, projected, H);
    double sum = 0; for (int i = 0; i < 6; ++i) sum += (projected[i] - target[i]).dot(projected[i] - target[i]);
    rms = sqrt(sum / 6);
    if (rms > 12) throw std::runtime_error("Six-corner fit exceeds 12 canonical pixels. Adjust corners or use the unchanged-layout reference.");
    return H;
}
// Find a blue sea-frame hexagon and map its vertices to the canonical board.
static Mat boundary(const Mat &image, double &rms) {
    double scale = std::min(1., 1200. / std::max(image.rows, image.cols));
    Mat small, blurred, hsv, mask;
    resize(image, small, cv::Size(), scale, scale); GaussianBlur(small, blurred, cv::Size(5, 5), 0);
    cvtColor(blurred, hsv, COLOR_BGR2HSV); inRange(hsv, Scalar(85, 65, 45), Scalar(130, 255, 255), mask);
    morphologyEx(mask, mask, MORPH_CLOSE, Mat::ones(11, 11, CV_8U));
    vector<vector<Point>> contours; findContours(mask, contours, RETR_EXTERNAL, CHAIN_APPROX_SIMPLE);
    std::sort(contours.begin(), contours.end(), [](auto &a, auto &b) { return contourArea(a) > contourArea(b); });
    vector<Point> best; double bestArea = 0;
    for (size_t i = 0; i < std::min<size_t>(5, contours.size()); ++i) {
        vector<Point> hull; convexHull(contours[i], hull); double area = contourArea(hull);
        if (area < 0.1 * small.total()) continue;
        for (double epsilon : {0.015, 0.02, 0.025, 0.03, 0.04}) {
            vector<Point> polygon; approxPolyDP(hull, polygon, epsilon * arcLength(hull, true), true);
            if (polygon.size() == 6) { if (area > bestArea) { best = polygon; bestArea = area; } break; }
        }
    }
    if (best.empty()) throw std::runtime_error("Please provide the correct board. A standard Catan sea frame and hex layout could not be found.");
    Point2d center; for (auto p : best) center += Point2d(p); center *= 1. / 6;
    std::sort(best.begin(), best.end(), [center](Point a, Point b) { return atan2(a.y - center.y, a.x - center.x) < atan2(b.y - center.y, b.x - center.x); });
    int start = 0; double error = 1e9;
    for (int i = 0; i < 6; ++i) {
        double e = std::abs(std::remainder(atan2(best[i].y - center.y, best[i].x - center.x) + 2 * CV_PI / 3, 2 * CV_PI));
        if (e < error) { start = i; error = e; }
        if (best[i].x <= 3 || best[i].y <= 3 || best[i].x >= small.cols - 4 || best[i].y >= small.rows - 4)
            throw std::runtime_error("Please provide a complete image. The detected frame is clipped and must be checked against the harbor regions.");
    }
    vector<Point2f> ordered;
    for (int i = 0; i < 6; ++i) ordered.emplace_back(best[(i + start) % 6].x / scale, best[(i + start) % 6].y / scale);
    return fit(ordered, rms);
}
// Use SIFT correspondences and RANSAC to align reference artwork; optionally mask land.
static Mat registerReference(const Mat &image, const Mat &reference, const Mat &referenceH, double &residual, bool frameOnly = false) {
    vector<KeyPoint> key[2]; Mat descriptors[2]; double scales[2]; Mat inputs[] = {image, reference};
    auto sift = SIFT::create(6000);
    for (int i = 0; i < 2; ++i) {
        scales[i] = std::min(1., 1600. / std::max(inputs[i].rows, inputs[i].cols));
        Mat small, gray; resize(inputs[i], small, cv::Size(), scales[i], scales[i]); cvtColor(small, gray, COLOR_BGR2GRAY);
        Mat featureMask;
        if (frameOnly && i == 1) {
            Mat canonical = Mat::zeros(Size, Size, CV_8U);
            vector<Point> outline; for (auto p : outerVertices()) outline.emplace_back(roundEven(p.x), roundEven(p.y));
            fillConvexPoly(canonical, outline, Scalar(255));
            Mat land = Mat::zeros(Size, Size, CV_8U);
            for (const auto &tile : grid()) fillConvexPoly(land, tile.polygon, Scalar(255));
            dilate(land, land, Mat::ones(19, 19, CV_8U)); canonical.setTo(0, land);
            Mat fullMask; warpPerspective(canonical, fullMask, referenceH.inv(), reference.size(), INTER_NEAREST);
            resize(fullMask, featureMask, small.size(), 0, 0, INTER_NEAREST);
        }
        sift->detectAndCompute(gray, featureMask, key[i], descriptors[i]);
        if (descriptors[i].empty()) throw std::runtime_error("Not enough reference features.");
    }
    vector<vector<DMatch>> matches; BFMatcher().knnMatch(descriptors[0], descriptors[1], matches, 2);
    vector<Point2f> source, target;
    for (auto &m : matches) if (m.size() == 2 && m[0].distance < 0.7 * m[1].distance) {
        vector<Point2f> p{key[1][m[0].trainIdx].pt / scales[1]}, projected;
        perspectiveTransform(p, projected, referenceH);
        if (pointPolygonTest(outerVertices(), projected[0], false) >= 0) {
            source.push_back(key[0][m[0].queryIdx].pt / scales[0]); target.push_back(projected[0]);
        }
    }
    if (source.size() < (frameOnly ? 10 : 16)) throw std::runtime_error("Not enough on-board reference matches.");
    setRNGSeed(27); Mat inliers; Mat H = findHomography(source, target, RANSAC, 3, inliers, 5000, 0.999);
    if (H.empty()) throw std::runtime_error("Reference RANSAC failed.");
    vector<Point2f> projected, kept, hull; vector<double> errors; perspectiveTransform(source, projected, H);
    for (size_t i = 0; i < source.size(); ++i) if (inliers.at<uchar>(static_cast<int>(i))) {
        kept.push_back(target[i]); errors.push_back(norm(projected[i] - target[i]));
    }
    if (kept.size() < (frameOnly ? 10 : 20)) throw std::runtime_error("Too few reference inliers.");
    convexHull(kept, hull); residual = quantile(errors, 0.5);
    if (kept.size() / double(source.size()) < 0.35 || contourArea(hull) / contourArea(outerVertices()) < 0.25 || residual > 2.5)
        throw std::runtime_error("Reference alignment failed spatial coverage or residual checks.");
    validateTransform(H, image); return H;
}
// Manual taps choose the physical starting corner. Frame artwork can refine
// their geometry, but must retain that choice instead of silently rotating it.
// Refine approximate manual corners against frame artwork while preserving the chosen top row.
static bool refineManualFrame(Result &result, const Mat &image, const Mat &reference,
                              const vector<Point2f> &manual) {
    if (reference.empty()) return false;
    Mat registered; double residual=0;
    try {
        double rms=0; auto referenceH=boundary(reference,rms);
        registered=registerReference(image,reference,referenceH,residual,true);
    } catch (const std::exception &) { return false; }
    vector<Point2f> projected; perspectiveTransform(manual,projected,registered);
    auto target=outerVertices(); double best=1e30; Mat chosen;
    for (int k=0;k<6;++k) {
        double a=k*CV_PI/3, c=cos(a), s=sin(a);
        Mat rotation=(Mat_<double>(3,3)<<c,-s,550-550*c+550*s,s,c,550-550*s-550*c,0,0,1);
        vector<Point2f> rotated; perspectiveTransform(projected,rotated,rotation);
        double sum=0; for (int i=0;i<6;++i) sum+=norm(rotated[i]-target[i])*norm(rotated[i]-target[i]);
        double error=sqrt(sum/6);
        if(error<best) { best=error; chosen=rotation*registered; result.frameRotation=k; }
    }
    if (best>85) throw std::runtime_error("Manual corners do not match the outer sea frame. Clear the points and tap the six outer blue corners clockwise, not land-tile corners or edge midpoints.");
    result.homography=chosen; result.residual=residual; result.mode="manual_refined";
    result.warning="Manual corner orientation retained; geometry refined using sea-frame artwork. Check the Grid preview before confirming.";
    return true;
}

// Texture alone can satisfy a broad Canny mask even when the grid is shifted.
// For unrefined manual geometry, require long, parallel tile-boundary segments.
// Verify that expected hex edges align with image lines when frame refinement is unavailable.
static void validateManualGrid(const Mat &warped) {
    Mat gray,edges; cvtColor(warped,gray,COLOR_BGR2GRAY); Canny(gray,edges,45,120);
    vector<Vec4i> lines; HoughLinesP(edges,lines,1,CV_PI/180,35,45,10);
    int supported=0;
    for(const auto &tile:grid()) {
        int sides=0;
        for(int k=0;k<6;++k) {
            Point2f a=tile.polygon[k], b=tile.polygon[(k+1)%6], d=b-a;
            double length=norm(d); d*=1/length;
            bool matched=false;
            for(const auto &line:lines) {
                Point2f p(line[0],line[1]), q(line[2],line[3]), direction=q-p;
                double n=norm(direction); if(n==0 || std::abs(direction.dot(d))/n<cos(12*CV_PI/180)) continue;
                double low=std::min((p-a).dot(d),(q-a).dot(d)), high=std::max((p-a).dot(d),(q-a).dot(d));
                if(std::min(length,high)-std::max(0.,low)<0.60*length) continue;
                // Measure at the overlapping edge, not remote Hough endpoints.
                Point2f middle=a+d*((std::max(0.,low)+std::min(length,high))/2), delta=middle-p;
                double distance=std::abs(direction.x*delta.y-direction.y*delta.x)/n;
                if(distance<=16) { matched=true; break; }
            }
            if(matched) ++sides;
        }
        if(sides>=4) ++supported;
    }
    if(supported<15) throw std::runtime_error("Manual calibration does not align the land hexes. Clear the corners and select the outer blue sea-frame corners, then check the Grid preview. A small corner-fit residual alone does not verify alignment.");
}
// Center and resize the binary digit ink to the template comparison canvas.
Mat normalizeGlyph(const Mat &binary) {
    vector<Point> pixels; findNonZero(binary, pixels); Mat output = Mat::zeros(64, 64, CV_8U);
    if (pixels.empty()) return output;
    Rect bounds = boundingRect(pixels); double scale = std::min(50. / bounds.width, 50. / bounds.height);
    int w = std::max(1, roundEven(bounds.width * scale)), h = std::max(1, roundEven(bounds.height * scale));
    resize(binary(bounds), output(Rect((64 - w) / 2, (64 - h) / 2, w, h)), cv::Size(w, h), 0, 0, INTER_NEAREST);
    return output;
}
// Find the cream token disc, refine its rim, and extract a normalized token crop.
static Mat detectToken(const Mat &image, Tile &tile) {
    Point center(roundEven(tile.center.x), roundEven(tile.center.y));
    Rect bounds(center.x - 67, center.y - 67, 135, 135);
    Mat crop = image(bounds), hsv, gray, blurred;
    cvtColor(crop, hsv, COLOR_BGR2HSV); cvtColor(crop, gray, COLOR_BGR2GRAY); GaussianBlur(gray, blurred, cv::Size(5, 5), 1);
    vector<Vec3f> circles; HoughCircles(blurred, circles, HOUGH_GRADIENT, 1, 16, 90, 23, 17, 29);
    Mat gx, gy; Sobel(gray, gx, CV_32F, 1, 0, 3); Sobel(gray, gy, CV_32F, 0, 1, 3);
    double best = -1e9; Vec3f selected;
    for (auto c : circles) {
        double offset = hypot(c[0] - 67, c[1] - 67); if (offset > 48) continue;
        int inside = 0, cream = 0;
        for (int y = 0; y < hsv.rows; ++y) for (int x = 0; x < hsv.cols; ++x) if (hypot(x - c[0], y - c[1]) < c[2] * 0.85) {
            ++inside; auto v = hsv.at<Vec3b>(y, x); cream += v[2] > 125 && (v[1] < 65 || (v[0] >= 10 && v[0] <= 38 && v[1] < 185));
        }
        double support = cream / double(std::max(1, inside)); if (support < 0.62) continue;
        // Cream-colored terrain can also contain circle-like edges. A token must
        // have a coherent rim around most angles, not just a pale interior.
        vector<double> rim;
        for(int k=0;k<96;++k) {
            double a=k*2*CV_PI/96, strongest=0;
            for(int dr=-2;dr<=2;++dr) {
                int x=std::clamp(roundEven(c[0]+(c[2]+dr)*cos(a)),0,134);
                int y=std::clamp(roundEven(c[1]+(c[2]+dr)*sin(a)),0,134);
                strongest=std::max(strongest,std::abs(gx.at<float>(y,x)*cos(a)+gy.at<float>(y,x)*sin(a)));
            }
            rim.push_back(strongest);
        }
        double score = support + 0.3*std::min(1.,quantile(rim,.4)/300.) - 0.12 * offset / 48 - 0.08 * std::abs(c[2] - 23) / 6;
        if (score > best) { best = score; selected = c; }
    }
    Mat mask = Mat::zeros(Size, Size, CV_8U);
    if (best < -1e8) return mask;
    double bestRing = -1; Vec3f refined;
    for (int dx = -7; dx <= 7; ++dx) for (int dy = -7; dy <= 7; ++dy) for (int r = 20; r <= 26; ++r) {
        vector<double> radial; double sum = 0;
        for (int k = 0; k < 96; ++k) {
            double a = k * 2 * CV_PI / 96;
            int x = std::clamp(roundEven(selected[0] + dx + r * cos(a)), 0, 134);
            int y = std::clamp(roundEven(selected[1] + dy + r * sin(a)), 0, 134);
            double value = std::abs(gx.at<float>(y, x) * cos(a) + gy.at<float>(y, x) * sin(a));
            radial.push_back(value); sum += std::min(value, 400.);
        }
        double score = quantile(radial, 0.4) + 0.3 * sum / 96;
        if (score > bestRing) { bestRing = score; refined = Vec3f(selected[0] + dx, selected[1] + dy, r); }
    }
    Point2f position(refined[0] + bounds.x, refined[1] + bounds.y); int r = static_cast<int>(refined[2]);
    circle(mask, Point(roundEven(position.x), roundEven(position.y)), r + 5, Scalar(255), FILLED);
    Mat patch; int edge = static_cast<int>(ceil(2.4 * r)); getRectSubPix(image, cv::Size(edge, edge), position, patch);
    resize(patch, tile.tokenCrop, cv::Size(128, 128), 0, 0, INTER_CUBIC); tile.token = true;
    return mask;
}
// Mask a possible central obstruction; this alone does not identify the Robber.
static Mat occlusionMask(const Mat &hsv, Tile &tile) {
    Mat candidate = Mat::zeros(Size, Size, CV_8U), output = candidate.clone();
    if (tile.token) return output;
    Point c(roundEven(tile.center.x), roundEven(tile.center.y));
    for (int y = c.y - 48; y <= c.y + 48; ++y) for (int x = c.x - 48; x <= c.x + 48; ++x) {
        auto v = hsv.at<Vec3b>(y, x);
        if ((x-c.x)*(x-c.x)+(y-c.y)*(y-c.y) < 48*48 && v[1] < 150 && v[2] < 180) candidate.at<uchar>(y,x) = 255;
    }
    morphologyEx(candidate, candidate, MORPH_OPEN, Mat::ones(3, 3, CV_8U));
    Mat labels, stats, centers; int n = connectedComponentsWithStats(candidate, labels, stats, centers);
    for (int k = 1; k < n; ++k) if (stats.at<int>(k, CC_STAT_AREA) >= 160) output.setTo(255, labels == k);
    tile.occlusion = countNonZero(output) > 200;
    if (tile.occlusion) { dilate(output, output, Mat::ones(11, 11, CV_8U)); circle(output, c, 45, Scalar(255), FILLED); }
    else output.setTo(0);
    return output;
}
// Combine rotated glyph similarity, ink color, and pip evidence; reject ambiguous digits.
static void readNumber(Tile &tile, const vector<GlyphTemplate> &templates) {
    if (!tile.token) return;
    Mat gray, hsv; cvtColor(tile.tokenCrop, gray, COLOR_BGR2GRAY); cvtColor(tile.tokenCrop, hsv, COLOR_BGR2HSV);
    vector<uchar> values;
    for (int y = 0; y < 128; ++y) for (int x = 0; x < 128; ++x) if (pow(x-63.5,2)+pow(y-63.5,2) < 35*35) values.push_back(gray.at<uchar>(y,x));
    Mat thresholded; double thresholdValue = threshold(Mat(values), thresholded, 0, 255, THRESH_BINARY | THRESH_OTSU);
    thresholdValue = std::min(quantile(vector<double>(values.begin(), values.end()), 0.7) * 0.85, thresholdValue + 20);
    Mat ink = Mat::zeros(128,128,CV_8U);
    for (int y = 0; y < 128; ++y) for (int x = 0; x < 128; ++x)
        if (pow(x-63.5,2)+pow(y-63.5,2) < 44*44 && gray.at<uchar>(y,x) < thresholdValue) ink.at<uchar>(y,x) = 255;
    Mat labels, stats, centers; int n = connectedComponentsWithStats(ink, labels, stats, centers);
    std::set<int> edge;
    for (int y = 0; y < 128; ++y) for (int x = 0; x < 128; ++x) {
        double d = pow(x-63.5,2)+pow(y-63.5,2); if (d >= 42*42 && d < 44*44) edge.insert(labels.at<int>(y,x));
    }
    vector<int> components; int largest = 0; Mat clean = Mat::zeros(ink.size(), CV_8U);
    for (int k = 1; k < n; ++k) if (stats.at<int>(k, CC_STAT_AREA) >= 7 && !edge.count(k)) {
        components.push_back(k); largest = std::max(largest, stats.at<int>(k, CC_STAT_AREA)); clean.setTo(255, labels == k);
    }
    tile.numberStatus = "requires_review"; if (components.empty()) return;
    int coloredInk = 0, redInk = 0;
    for (int y = 0; y < 128; ++y) for (int x = 0; x < 128; ++x) if (clean.at<uchar>(y,x)) {
        auto p = hsv.at<Vec3b>(y,x);
        if (p[1] > 60) { ++coloredInk; if (p[0] < 14 || p[0] > 165) ++redInk; }
    }
    // Red straddles the 0/180 hue boundary; brightness alone is not ink color.
    bool red = coloredInk > 30 && redInk > 0.55 * countNonZero(clean);
    Mat glyph = Mat::zeros(128,128,CV_8U); vector<Point2d> pipCenters;
    for (int k : components) if (stats.at<int>(k, CC_STAT_AREA) >= std::max(55., 0.23*largest)) glyph.setTo(255, labels == k);
    Moments momentsValue = moments(glyph, true); if (!momentsValue.m00) return;
    Point2d digit(momentsValue.m10/momentsValue.m00, momentsValue.m01/momentsValue.m00), pip;
    for (int k : components) if (stats.at<int>(k, CC_STAT_AREA) < std::max(55.,0.23*largest)) {
        Point2d p(centers.at<double>(k,0),centers.at<double>(k,1)); if (norm(p-digit) > 10) { pipCenters.push_back(p); pip += p; }
    }
    if (pipCenters.empty() || pipCenters.size() > 5) return;
    tile.pipCount = static_cast<int>(pipCenters.size());
    pip *= 1./pipCenters.size(); Point2d down = pip-digit; double angle = atan2(down.y,down.x)*180/CV_PI-90;
    if (pipCenters.size() > 1) {
        Mat points(static_cast<int>(pipCenters.size()),2,CV_64F);
        for (int i=0;i<points.rows;++i) { points.at<double>(i,0)=pipCenters[i].x-pip.x; points.at<double>(i,1)=pipCenters[i].y-pip.y; }
        SVD svd(points); Point2d normal(-svd.vt.at<double>(0,1),svd.vt.at<double>(0,0)); if (normal.dot(down)<0) normal *= -1;
        double lineError=0; for (auto p : pipCenters) lineError=std::max(lineError,std::abs((p-pip).dot(normal)));
        if (lineError>5) return;
        angle=atan2(normal.y,normal.x)*180/CV_PI-90;
    }
    Mat upright; warpAffine(glyph,upright,getRotationMatrix2D(Point2f(63.5,63.5),angle,1),cv::Size(128,128),INTER_NEAREST);
    glyph=normalizeGlyph(upright); std::map<int,double> scores;
    for (auto &t : templates) {
        if ((t.number==6 || t.number==8)!=red) continue;
        double best=0;
        for (double a : {-6.,-3.,0.,3.,6.}) {
            Mat rotated, aa, bb, da, db, inverseA, inverseB, intersection;
            warpAffine(glyph,rotated,getRotationMatrix2D(Point2f(31.5,31.5),a,1),cv::Size(64,64));
            aa=rotated>127; bb=t.glyph>127; bitwise_not(aa,inverseA); bitwise_not(bb,inverseB);
            distanceTransform(inverseA,da,DIST_L2,3); distanceTransform(inverseB,db,DIST_L2,3); bitwise_and(aa,bb,intersection);
            double chamfer=(mean(da,bb)[0]+mean(db,aa)[0])/2;
            double dice=2.*countNonZero(intersection)/std::max(1,countNonZero(aa)+countNonZero(bb));
            best=std::max(best,0.5*dice+0.5*exp(-chamfer/3));
        }
        scores[t.number]=std::max(scores[t.number],best);
    }
    vector<std::pair<double,int>> ranking; for (auto [number,score] : scores) ranking.emplace_back(score,number);
    std::sort(ranking.rbegin(),ranking.rend()); if (ranking.empty()) return;
    tile.numberScore=ranking[0].first; tile.candidate=ranking[0].second;
    tile.margin=ranking.size()>1 ? ranking[0].first-ranking[1].first : 1;
    // Pips supply independent evidence, not a replacement for a readable glyph.
    // Keep both numbers with the same pip count (e.g. 3/11 or 2/12) in competition.
    auto expectedPips = [](int n) { return 6 - std::abs(7 - n); };
    vector<std::pair<double,int>> compatible;
    for (auto item : ranking) if (expectedPips(item.second) == tile.pipCount) compatible.push_back(item);
    const bool pipGeometry = norm(down) >= 14 && norm(down) <= 45;
    if (tile.numberScore>=0.65 && tile.margin>=0.06) {
        tile.number=tile.candidate; tile.numberStatus="recognized";
    } else if (pipGeometry && !compatible.empty() && compatible[0].second==tile.candidate) {
        double compatibleMargin = compatible.size()>1 ? compatible[0].first-compatible[1].first : 1;
        if (tile.numberScore>=0.75 && compatibleMargin>=0.06) {
            tile.number=tile.candidate; tile.numberStatus="recognized";
        }
    }
}
// Reference and query use the same local border normalization and inner mask.
// Fixed image coordinates or the board inventory never determine terrain labels.
// Normalize local lighting and compare masked HSV/texture features to terrain exemplars.
static Mat readTerrain(const Mat &image, const Mat &valid, const Mat &token, const Mat &occlusion,
                       Tile &tile, const vector<Profile> &profiles) {
    auto polygonMask = [&](double scale) {
        Mat m=Mat::zeros(Size,Size,CV_8U); vector<Point> polygon;
        for (int k=0;k<6;++k) { double a=(k*60-90)*CV_PI/180;
            polygon.emplace_back(roundEven(tile.center.x+scale*90*cos(a)),roundEven(tile.center.y+scale*90*sin(a))); }
        fillConvexPoly(m,polygon,Scalar(255)); return m;
    };
    Mat ring=polygonMask(0.98)-polygonMask(0.82); bitwise_and(ring,valid,ring);
    Rect roi(roundEven(tile.center.x)-91,roundEven(tile.center.y)-91,183,183);
    vector<double> channel[3];
    for (int y=roi.y;y<roi.br().y;++y) for (int x=roi.x;x<roi.br().x;++x) if (ring.at<uchar>(y,x)) {
        auto p=image.at<Vec3b>(y,x); for(int k=0;k<3;++k) channel[k].push_back(p[k]);
    }
    Vec3d gain; for(int k=0;k<3;++k) gain[k]=220./std::max(40.,quantile(channel[k],0.75));
    Mat normalized(image(roi).size(),CV_8UC3);
    for(int y=0;y<roi.height;++y) for(int x=0;x<roi.width;++x) {
        auto p=image.at<Vec3b>(roi.y+y,roi.x+x);
        normalized.at<Vec3b>(y,x)=Vec3b(saturate_cast<uchar>(p[0]*gain[0]),saturate_cast<uchar>(p[1]*gain[1]),saturate_cast<uchar>(p[2]*gain[2]));
    }
    Mat hsv; cvtColor(normalized,hsv,COLOR_BGR2HSV);
    Mat mask=polygonMask(.74); bitwise_and(mask,valid,mask); mask.setTo(0,(token>0)|(occlusion>0));
    // Exclude the center even on the empty reference: number, robber and center
    // artwork otherwise change the feature distribution between captures.
    circle(mask,Point(roundEven(tile.center.x),roundEven(tile.center.y)),46,Scalar(0),FILLED);
    vector<double> saturation,brightness; double real=0,imag=0,sum=0,sum2=0;
    for(int y=0;y<roi.height;++y) for(int x=0;x<roi.width;++x) if(mask.at<uchar>(roi.y+y,roi.x+x)) {
        auto p=hsv.at<Vec3b>(y,x);
        if(p[2]<25 || (p[2]>250 && p[1]<15)) { mask.at<uchar>(roi.y+y,roi.x+x)=0; continue; }
        saturation.push_back(p[1]); brightness.push_back(p[2]); sum+=p[2]; sum2+=p[2]*p[2];
        real+=p[1]*cos(p[0]*2*CV_PI/180); imag+=p[1]*sin(p[0]*2*CV_PI/180);
    }
    tile.sampledPixels=static_cast<int>(saturation.size()); if(tile.sampledPixels<500) return mask;
    double hue=atan2(imag,real)*180/(2*CV_PI); if(hue<0) hue+=180;
    tile.hsv=Vec3d(hue,quantile(saturation,.5),quantile(brightness,.5));
    double meanValue=sum/tile.sampledPixels;
    tile.appearance=Vec<double,5>(hue,tile.hsv[1],tile.hsv[2],sqrt(std::max(0.,sum2/tile.sampledPixels-meanValue*meanValue)),quantile(brightness,.9)-quantile(brightness,.1));
    // Hue is more stable than absolute saturation across this board's lighting;
    // value variation distinguishes illustrated fields from smoother sand.
    const Vec<double,5> scales(5,140,100,10,25); double best=1e9;
    for(auto &profile:profiles) {
        // A readable number token is positive local evidence against Desert.
        // An absent/occluded token does not imply Desert or a hidden number.
        if(profile.name=="desert" && tile.number>0) continue;
        for(auto f:profile.appearance) {
            double distance2=0;
            for(int k=0;k<5;++k) {
                double difference=std::abs(f[k]-tile.appearance[k]);
                if(k==0) { difference=std::min(difference,180-difference);
                    difference*=std::min(1.,std::max(f[1],tile.appearance[1])/45.); }
                distance2+=pow(difference/scales[k],2);
            }
            if(distance2<best) { best=distance2; tile.terrain=profile.name; }
        }
    }
    tile.terrainScore=exp(-best/2); return mask;
}
// Check geometric coverage of the land, coastline, and this edition's nine
// harbor label ROIs. These checks do not classify ratios/resources or occlusion.
// Check visible land edges and coverage of coastline and harbor label regions.
static void validateBoardContent(Result &result, const Mat &valid) {
    Mat gray, edges, nearEdge; cvtColor(result.warped, gray, COLOR_BGR2GRAY);
    Canny(gray, edges, 45, 120); dilate(edges, nearEdge, Mat::ones(13,13,CV_8U));
    Mat land = Mat::zeros(Size,Size,CV_8U);
    int supported=0;
    for (const auto &tile : grid()) {
        fillConvexPoly(land,tile.polygon,Scalar(255));
        int hits=0,total=0;
        for (int k=0;k<6;++k) for (int j=2;j<19;++j) {
            Point2f a=tile.polygon[k], b=tile.polygon[(k+1)%6];
            Point2f p=a+(b-a)*(j/20.f); ++total;
            hits += nearEdge.at<uchar>(roundEven(p.y),roundEven(p.x))>0;
        }
        if (hits/double(total)>=0.50) ++supported;
    }
    result.verifiedHexes=supported;
    if (supported<15) throw std::runtime_error("Please provide the correct board. The expected 19-hex layout could not be verified. Check the photo and calibration corners.");
    Mat missing; bitwise_not(valid,missing);
    Mat lostLand; bitwise_and(missing,land,lostLand);
    if (countNonZero(lostLand)>80) throw std::runtime_error("Please provide a complete image. Land hexes or number-token regions are cropped out.");
    vector<Point> outline; for(auto p:outerVertices()) outline.emplace_back(roundEven(p.x),roundEven(p.y));
    Mat frame=Mat::zeros(Size,Size,CV_8U); fillConvexPoly(frame,outline,Scalar(255));
    Mat lostFrame; bitwise_and(frame,missing,lostFrame); result.frameClipped=countNonZero(lostFrame)>80;
    Mat coast; dilate(land,coast,Mat::ones(61,61,CV_8U)); bitwise_and(coast,frame,coast);
    Mat lostCoast; bitwise_and(coast,missing,lostCoast);
    if (countNonZero(lostCoast)>80) throw std::runtime_error("Please provide a complete image. Coastline or harbor connections are cropped out.");
    const vector<Point2f> harborCenters={{475,175},{775,172},{932,418},{914,676},{766,943},{474,950},{258,800},{105,540},{240,285}};
    // Artwork matching fixes the reference orientation. Manual/boundary calibration
    // does not, so check all six possible rotations instead of guessing the harbor order.
    int orientations=(result.mode=="automatic_frame" || result.mode=="automatic_reference" || result.mode=="manual_refined") ? 1 : 6;
    for (int index=0;index<orientations;++index) for (auto center:harborCenters) {
        int rotation=index+result.frameRotation;
        double angle=rotation*CV_PI/3, x=center.x-550, y=center.y-550;
        Point p(roundEven(550+x*cos(angle)-y*sin(angle)),roundEven(550+x*sin(angle)+y*cos(angle)));
        Mat region=Mat::zeros(Size,Size,CV_8U); circle(region,p,29,Scalar(255),FILLED);
        Mat lost; bitwise_and(region,missing,lost);
        // A tiny raster tolerance allows the measured homography's subpixel error.
        if (countNonZero(lost)>20) throw std::runtime_error("Please provide a complete image. A harbor label is cropped out; all nine harbor regions must remain visible.");
    }
    result.harborRegionsComplete=true;
    if (result.frameClipped) result.warning += " The outer sea frame is cropped, but land, coastline and harbor label regions remain inside the image. Check the grid before confirming.";

}
// Choose manual, full-reference, frame-artwork, or boundary alignment and validate coverage.
Result calibrate(const Mat &image, const Mat &reference, const vector<Point2f> &manual, const Mat &frameReference) {
    if (image.empty() || image.type()!=CV_8UC3) throw std::runtime_error("The image could not be decoded.");
    Result result; setNumThreads(2);
    if (!manual.empty()) {
        result.homography=fit(manual,result.residual); result.mode="manual";
        refineManualFrame(result,image,frameReference,manual);
    }
    else if (!reference.empty()) {
        try { double rms=0; auto referenceH=boundary(reference,rms); result.homography=registerReference(image,reference,referenceH,result.residual); result.mode="automatic_reference"; }
        catch (const std::exception &e) { result.warning=std::string("Reference matching failed: ")+e.what()+" Used boundary calibration instead."; }
    }
    if (result.homography.empty()) {
        std::string boundaryFailure;
        try { result.homography=boundary(image,result.residual); result.mode="automatic_boundary"; }
        catch (const std::exception &e) { boundaryFailure=e.what(); }
        // Match only the sea/harbor artwork, never the rearrangeable land tiles.
        if (!frameReference.empty()) {
            try {
                double rms=0, residual=0; auto frameH=boundary(frameReference,rms);
                auto candidate=registerReference(image,frameReference,frameH,residual,true);
                result.homography=candidate; result.residual=residual; result.mode="automatic_frame";
            } catch (const std::exception &e) {
                // A well-matched frame can reveal missing land even when boundary detection failed.
                if (std::string(e.what()).find("Please provide a complete image.") == 0) throw;
                // Otherwise keep a valid geometric boundary fit if available.
            }
        }
        if (result.homography.empty()) throw std::runtime_error(boundaryFailure.empty() ? "Please provide the correct board. No reliable edge and hex layout was found." : boundaryFailure);
    }
    validateTransform(result.homography,image);
    warpPerspective(image,result.warped,result.homography,cv::Size(Size,Size));
    if(result.mode=="manual") validateManualGrid(result.warped);
    Mat valid; warpPerspective(Mat(image.size(),CV_8U,Scalar(255)),valid,result.homography,cv::Size(Size,Size),INTER_NEAREST);
    validateBoardContent(result, valid);
    return result;
}
// Calibrate, detect tokens/occlusion, classify each hex, and build review diagnostics.
Result recognize(const Mat &image, const Mat &reference, const vector<Point2f> &manual,
                 const vector<Profile> &profiles, const Vec3d &scales, const vector<GlyphTemplate> &templates, const Mat &frameReference) {
    if (image.empty() || image.type()!=CV_8UC3) throw std::runtime_error("The image could not be decoded.");
    if (profiles.size()!=6 || templates.empty()) throw std::runtime_error("CV resource files are missing.");
    for (int i=0;i<3;++i) if (!(scales[i]>0)) throw std::runtime_error("Invalid terrain distance scales.");
    for (auto &p:profiles) if(p.appearance.empty()) throw std::runtime_error("Terrain appearance resources are missing. Rebuild the app bundle.");
    Result result = calibrate(image, reference, manual, frameReference);
    Mat valid; warpPerspective(Mat(image.size(),CV_8U,Scalar(255)),valid,result.homography,cv::Size(Size,Size),INTER_NEAREST);
    Mat hsv; cvtColor(result.warped,hsv,COLOR_BGR2HSV); result.overlay=result.warped.clone(); result.sampling=Mat::zeros(Size,Size,CV_8U);
    result.tiles=grid();
    for (auto &t : result.tiles) {
        Mat token=detectToken(result.warped,t), occlusion=occlusionMask(hsv,t);
        readNumber(t,templates);
        Mat sampling=readTerrain(result.warped,valid,token,occlusion,t,profiles); bitwise_or(result.sampling,sampling,result.sampling);
        if (t.occlusion) { t.number=0; t.numberStatus="occluded"; }
        if (t.terrain=="desert" && !t.token) { t.number=0; t.numberStatus="expected_absent"; }
        polylines(result.overlay,vector<vector<Point>>{t.polygon},true,Scalar(220,40,230),2,LINE_AA);
        putText(result.overlay,t.id,Point(roundEven(t.center.x)-26,roundEven(t.center.y)-45),FONT_HERSHEY_SIMPLEX,0.45,Scalar(255,255,255),2,LINE_AA);
    }
    return result;
}
}
