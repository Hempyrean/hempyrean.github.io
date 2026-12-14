///////////////////////////////////////////////////////////////////////////////
// FrustumTests.cpp
//
// Checks the bounding volumes and the frustum test:
//   1) each mesh's bounds really hold the mesh, and they scale and move
//      with the world matrix
//   2) parts in front of the camera are kept, and parts behind, beside,
//      or past the far plane are culled, for both projections
//   3) a broken camera matrix never hides anything (fail open)
//   4) culling on the real scene: everything is visible from the starting
//      camera, and turning the camera away culls the parts it cannot see
//
// CS 499 Computer Science Capstone, Milestone Three
// Author: Mardi Hem
///////////////////////////////////////////////////////////////////////////////
#include "TestFramework.h"
#include "TestScene.h"
#include "Bounds.h"
#include "Frustum.h"

#include <limits>

namespace
{
	BoundingSphere Sphere(float x, float y, float z, float r)
	{
		BoundingSphere s;
		s.center = glm::vec3(x, y, z);
		s.radius = r;
		return s;
	}

	// camera at the origin looking down -Z
	Frustum ForwardCamera()
	{
		return Frustum::FromMatrix(testscene::CameraLookingAlong(glm::vec3(0.0f), glm::vec3(0, 0, -1)));
	}
}

// ---------------- bounds ----------------

TEST(MeshBoundsHoldTheMeshCorners)
{
	// spot checks against the vertex data in ShapeMeshes.cpp
	CHECK(Bounds::LocalBoxFor(MeshType::Box).Contains(glm::vec3(0.5f, -0.5f, 0.5f)));
	CHECK(Bounds::LocalBoxFor(MeshType::Cylinder).Contains(glm::vec3(1.0f, 1.0f, 0.0f)));
	CHECK(Bounds::LocalBoxFor(MeshType::Plane).Contains(glm::vec3(-1.0f, 0.0f, 1.0f)));
	CHECK(Bounds::LocalBoxFor(MeshType::Torus).Contains(glm::vec3(1.3f, 0.0f, 0.0f)));
	CHECK(Bounds::LocalBoxFor(MeshType::Pyramid4).Contains(glm::vec3(0.0f, 0.5f, 0.0f)));
	CHECK(!Bounds::LocalBoxFor(MeshType::Box).Contains(glm::vec3(0.6f, 0.0f, 0.0f)));
}

TEST(SphereHoldsEveryCornerOfItsBox)
{
	const MeshType meshes[] = { MeshType::Box, MeshType::Plane, MeshType::Cylinder, MeshType::Cone,
		MeshType::Prism, MeshType::Pyramid4, MeshType::Sphere, MeshType::HalfSphere,
		MeshType::TaperedCylinder, MeshType::Torus };
	for (MeshType mesh : meshes)
	{
		const BoundingBox box = Bounds::LocalBoxFor(mesh);
		const BoundingSphere sphere = Bounds::SphereAround(box);
		for (int corner = 0; corner < 8; ++corner)
		{
			const glm::vec3 point(
				(corner & 1) ? box.max.x : box.min.x,
				(corner & 2) ? box.max.y : box.min.y,
				(corner & 4) ? box.max.z : box.min.z);
			CHECK(glm::length(point - sphere.center) <= sphere.radius + 1e-5f);
		}
	}
}

TEST(TransformedSphereUsesLargestScale)
{
	Transform t;
	t.scale = glm::vec3(2.0f, 5.0f, 1.0f);
	t.position = glm::vec3(10.0f, 0.0f, 0.0f);
	const BoundingSphere world = Bounds::Transformed(Sphere(0, 1, 0, 1.0f), t.ToMatrix());
	CHECK_NEAR(world.radius, 5.0f, 1e-5f);
	CHECK_NEAR(world.center.x, 10.0f, 1e-5f);
	CHECK_NEAR(world.center.y, 5.0f, 1e-5f);
}

// ---------------- frustum planes ----------------

TEST(FrustumPlanesAreNormalized)
{
	const Frustum frustum = ForwardCamera();
	CHECK(frustum.IsValid());
	for (int i = 0; i < 6; ++i)
	{
		const glm::vec4& plane = frustum.PlaneAt(static_cast<Frustum::Plane>(i));
		CHECK_NEAR(glm::length(glm::vec3(plane)), 1.0f, 1e-5f);
	}
	// near plane faces forward, down -Z, and sits 0.1 in front of the camera
	const glm::vec4& nearPlane = frustum.PlaneAt(Frustum::Plane::Near);
	CHECK_NEAR(nearPlane.z, -1.0f, 1e-4f);
	CHECK_NEAR(nearPlane.w, -0.1f, 1e-3f);
}

TEST(FrustumKeepsWhatIsInFront)
{
	const Frustum frustum = ForwardCamera();
	CHECK(frustum.Classify(Sphere(0, 0, -10, 1)) == Frustum::Containment::Inside);
	CHECK(frustum.IsVisible(Sphere(0, 0, -99, 0.5f)));
}

TEST(FrustumCullsWhatIsBehindBesideOrTooFar)
{
	const Frustum frustum = ForwardCamera();
	CHECK(frustum.Classify(Sphere(0, 0, 10, 1)) == Frustum::Containment::Outside);     // behind
	CHECK(frustum.Classify(Sphere(-60, 0, -10, 1)) == Frustum::Containment::Outside);  // far left
	CHECK(frustum.Classify(Sphere(0, 40, -10, 1)) == Frustum::Containment::Outside);   // above
	CHECK(frustum.Classify(Sphere(0, 0, -150, 1)) == Frustum::Containment::Outside);   // past far plane
}

TEST(FrustumKeepsSpheresThatCrossAnEdge)
{
	// the sphere's center is behind the camera, but it is big enough to
	// reach into view, so it must be drawn
	const Frustum frustum = ForwardCamera();
	CHECK(frustum.Classify(Sphere(0, 0, 0.5f, 2.0f)) == Frustum::Containment::Intersecting);
	CHECK(frustum.IsVisible(Sphere(0, 0, 0.5f, 2.0f)));
}

TEST(FrustumWorksWithOrthographicView)
{
	const glm::mat4 view = glm::lookAt(glm::vec3(0.0f), glm::vec3(0, 0, -1), glm::vec3(0, 1, 0));
	const glm::mat4 ortho = glm::ortho(-12.5f, 12.5f, -10.0f, 10.0f, 0.1f, 100.0f);
	const Frustum frustum = Frustum::FromMatrix(ortho * view);
	CHECK(frustum.IsValid());
	CHECK(frustum.IsVisible(Sphere(12.0f, 0, -50, 0.1f)));
	CHECK(!frustum.IsVisible(Sphere(14.0f, 0, -50, 0.1f)));
	CHECK(!frustum.IsVisible(Sphere(0, 11.0f, -50, 0.1f)));
}

TEST(BrokenCameraMatrixFailsOpen)
{
	glm::mat4 broken(1.0f);
	broken[2][2] = std::numeric_limits<float>::quiet_NaN();
	const Frustum nanFrustum = Frustum::FromMatrix(broken);
	CHECK(!nanFrustum.IsValid());
	CHECK(nanFrustum.IsVisible(Sphere(0, 0, 1000, 1)));

	const Frustum zeroFrustum = Frustum::FromMatrix(glm::mat4(0.0f));
	CHECK(!zeroFrustum.IsValid());
	CHECK(zeroFrustum.IsVisible(Sphere(0, 0, 0, 1)));

	// a broken sphere is drawn rather than hidden
	const Frustum good = ForwardCamera();
	CHECK(good.IsVisible(Sphere(std::numeric_limits<float>::infinity(), 0, 0, 1)));
}

// ---------------- culling the real scene ----------------

TEST(StartingCameraSeesTheWholeScene)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	RenderQueue queue;
	FrameStats stats;
	planner.Plan(testscene::StartingCamera(), testscene::kCameraPosition, queue, stats);
	CHECK_EQ(stats.totalParts, static_cast<std::size_t>(26));
	CHECK_EQ(stats.culledParts, static_cast<std::size_t>(0));
	CHECK_EQ(stats.drawnParts, static_cast<std::size_t>(26));
}

TEST(TurningAwayCullsTheObjects)
{
	// looking straight back, away from all five objects
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	RenderQueue queue;
	FrameStats stats;
	const glm::vec3 position(0.0f, 5.0f, 12.0f);
	planner.Plan(testscene::CameraLookingAlong(position, glm::vec3(0, 0, 1)), position, queue, stats);

	CHECK_EQ(stats.culledParts, static_cast<std::size_t>(26));
	CHECK_EQ(stats.drawnParts, static_cast<std::size_t>(0));
	CHECK_EQ(stats.culledParts + stats.drawnParts, stats.totalParts);
}

TEST(LookingAtOneObjectCullsTheOthers)
{
	// close to the green figurine (north point) and looking down at it
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	RenderQueue queue;
	FrameStats stats;
	const glm::vec3 figurine = HardcodedSceneSource::PentagramPoint(0);
	const glm::vec3 position = figurine + glm::vec3(0.0f, 1.5f, 0.0f);
	planner.Plan(testscene::CameraLookingAlong(position, glm::vec3(0.0f, -1.0f, -0.05f)), position, queue, stats);

	CHECK(stats.culledParts > 0);
	CHECK(stats.drawnParts < stats.totalParts);
	// the figurine's own parts must still be drawn
	bool stemDrawn = false;
	for (const RenderItem& entry : queue.Items())
	{
		if (planner.Items()[entry.drawIndex].name == "green_mushroom_figurine/stem")
		{
			stemDrawn = true;
		}
	}
	CHECK(stemDrawn);
}

TEST(CullingCanBeTurnedOff)
{
	const SceneDefinition scene = testscene::Load();
	RenderPlanner planner;
	CHECK(testscene::BuildPlanner(planner, scene));
	planner.SetCullingEnabled(false);
	RenderQueue queue;
	FrameStats stats;
	const glm::vec3 position(0.0f, 5.0f, 12.0f);
	planner.Plan(testscene::CameraLookingAlong(position, glm::vec3(0, 0, 1)), position, queue, stats);
	CHECK_EQ(stats.culledParts, static_cast<std::size_t>(0));
	CHECK_EQ(stats.drawnParts, static_cast<std::size_t>(26));
}

TEST(TransformedBoxHoldsTheRotatedCorners)
{
	Transform t;
	t.scale = glm::vec3(2.0f, 1.0f, 1.0f);
	t.rotationDegrees = glm::vec3(0.0f, 45.0f, 30.0f);
	t.position = glm::vec3(3.0f, -1.0f, 2.0f);
	const glm::mat4 m = t.ToMatrix();
	const BoundingBox local = Bounds::LocalBoxFor(MeshType::Box);
	const BoundingBox world = Bounds::Transformed(local, m);
	for (int corner = 0; corner < 8; ++corner)
	{
		const glm::vec3 point(
			(corner & 1) ? local.max.x : local.min.x,
			(corner & 2) ? local.max.y : local.min.y,
			(corner & 4) ? local.max.z : local.min.z);
		const glm::vec3 moved = glm::vec3(m * glm::vec4(point, 1.0f));
		BoundingBox padded = world;
		padded.min -= glm::vec3(1e-4f);
		padded.max += glm::vec3(1e-4f);
		CHECK(padded.Contains(moved));
	}
}

TEST(BoxTestCullsWhatTheSphereCannot)
{
	// a long flat box beside the view: its sphere reaches into view, but
	// the box itself does not
	const Frustum frustum = ForwardCamera();
	BoundingBox floorBox{ glm::vec3(-20.0f, -0.01f, 1.0f), glm::vec3(20.0f, 0.0f, 21.0f) };
	CHECK(frustum.Classify(Bounds::SphereAround(floorBox)) == Frustum::Containment::Intersecting);
	CHECK(frustum.Classify(floorBox) == Frustum::Containment::Outside);
}
