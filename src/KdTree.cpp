#include "KdTree.h"

#include <algorithm>
#include <limits>

AABB computeBox(const std::vector<Triangle>& triangles, const std::vector<int>& indices) {
    const float inf = std::numeric_limits<float>::infinity();

    // Startwerte: min = +unendlich (jede Zahl ist kleiner), max = -unendlich (jede Zahl ist groesser)
    AABB box = {{inf, inf, inf}, {-inf, -inf, -inf}};

    for (int i : indices) {
        const Triangle& t = triangles[i];
        for (const Vec3& p : {t.a, t.b, t.c}) { // alle drei Ecken des Dreiecks
            box.min.x = std::min(box.min.x, p.x);
            box.min.y = std::min(box.min.y, p.y);
            box.min.z = std::min(box.min.z, p.z);
            box.max.x = std::max(box.max.x, p.x);
            box.max.y = std::max(box.max.y, p.y);
            box.max.z = std::max(box.max.z, p.z);
        }
    }
    return box;
}

// Achse mit der laengsten Seite des Kastens; bei Gleichstand gewinnt die erste (x vor y vor z).
static int longestAxis(const AABB& box) {
    int   axis = 0;
    float best = get(box.max, 0) - get(box.min, 0);
    for (int a = 1; a < 3; ++a) {
        float extent = get(box.max, a) - get(box.min, a);
        if (extent > best) { // nur echt laenger ersetzt -> Gleichstand bleibt bei der ersten Achse
            best = extent;
            axis = a;
        }
    }
    return axis;
}

// Rekursiver Aufbau eines Knotens.
// indices = Dreiecke, die (ganz oder teilweise) in box liegen.
static std::unique_ptr<KdNode> buildNode(const std::vector<Triangle>& triangles,
                                         std::vector<int> indices, const AABB& box, int depth,
                                         const KdParams& params) {
    auto node = std::make_unique<KdNode>();
    node->box = box;

    const int n = static_cast<int>(indices.size());

    // Abbruch 1 + 2: zu wenige Dreiecke oder zu tief -> Blatt
    if (n < params.minTriangles || depth >= params.maxDepth) {
        node->triangles = std::move(indices);
        return node;
    }

    // 1. Teilungsachse = laengste Seite des Kastens
    const int axis = longestAxis(box);

    // 2. Median der Schwerpunkte auf dieser Achse
    std::vector<float> centroids;
    centroids.reserve(n);
    for (int i : indices) {
        const Triangle& t = triangles[i];
        centroids.push_back((get(t.a, axis) + get(t.b, axis) + get(t.c, axis)) / 3.0f);
    }
    // nth_element sortiert nur so weit, dass an Position n/2 der Wert steht, der dort beim
    // vollstaendigen Sortieren stehen wuerde (= Median) -> O(n) statt O(n log n)
    const int mid = n / 2;
    std::nth_element(centroids.begin(), centroids.begin() + mid, centroids.end());
    const float split = centroids[mid];

    // 3. Dreiecke aufteilen: ragt ein Dreieck ueber die Ebene, kommt es in beide Kinder.
    //    Ein Dreieck, das die Ebene nur BERUEHRT (z. B. Hauswand, die bei y = 0 auf dem Boden
    //    steht), kommt nur auf die Seite, in der es wirklich liegt. Ein flaches Dreieck genau IN
    //    der Ebene (z. B. Boden bei y = 0) kommt nach links. Sonst landen bei einer Teilung am
    //    Boden alle Dreiecke in beiden Kindern und die Teilung bringt nichts.
    std::vector<int> leftIdx, rightIdx;
    for (int i : indices) {
        const Triangle& t = triangles[i];
        const float lo = std::min({get(t.a, axis), get(t.b, axis), get(t.c, axis)});
        const float hi = std::max({get(t.a, axis), get(t.b, axis), get(t.c, axis)});
        const bool inPlane = (lo == split && hi == split);
        if (lo < split || inPlane) leftIdx.push_back(i); // liegt (auch) links
        if (hi > split)            rightIdx.push_back(i); // liegt (auch) rechts
    }

    // Abbruch 3: Teilung bringt nichts, ein Kind haette wieder alle Dreiecke -> Blatt
    if (static_cast<int>(leftIdx.size()) == n || static_cast<int>(rightIdx.size()) == n) {
        node->triangles = std::move(indices);
        return node;
    }

    // 4. Kasten an der Ebene in zwei Kaesten teilen (Raumaufteilung)
    AABB leftBox  = box;
    AABB rightBox = box;
    set(leftBox.max, axis, split);
    set(rightBox.min, axis, split);

    node->axis  = axis;
    node->split = split;

    // 5. rekursiv weiter
    node->left  = buildNode(triangles, std::move(leftIdx), leftBox, depth + 1, params);
    node->right = buildNode(triangles, std::move(rightIdx), rightBox, depth + 1, params);
    return node;
}

std::unique_ptr<KdNode> buildKdTree(const std::vector<Triangle>& triangles, const KdParams& params) {
    std::vector<int> all(triangles.size());
    for (int i = 0; i < static_cast<int>(all.size()); ++i) all[i] = i;

    const AABB rootBox = computeBox(triangles, all); // Kasten um die ganze Szene
    return buildNode(triangles, std::move(all), rootBox, 0, params);
}

static void collectStats(const KdNode& node, int depth, KdStats& s) {
    ++s.nodes;
    if (node.isLeaf()) {
        const int count = static_cast<int>(node.triangles.size());
        ++s.leaves;
        if (count == 0) ++s.emptyLeaves;
        s.maxDepth     = std::max(s.maxDepth, depth);
        s.triangleRefs += count;
        s.maxInLeaf    = std::max(s.maxInLeaf, count);
        return;
    }
    collectStats(*node.left, depth + 1, s);
    collectStats(*node.right, depth + 1, s);
}

KdStats computeStats(const KdNode& root) {
    KdStats s;
    collectStats(root, 0, s);
    return s;
}
