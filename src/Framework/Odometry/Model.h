#ifndef _INTEGER_RAY_FRAMEWORK_ODOMETRY_MODEL_h_
#define _INTEGER_RAY_FRAMEWORK_ODOMETRY_MODEL_h_

#include <Components/Odometry/Model.h>

namespace IntegerRay
{
	namespace Odometry
	{
		using counter_t = ::Inertia::Components::Odometry::counter_t;
		using duration_seconds_t = ::Inertia::Components::Odometry::duration_seconds_t;

		/// <summary>
		/// Base light/lamp odometry metrics tracking cumulative powered-on and powered-off duration.
		/// Composes with Inertia::Components::Odometry::OdometryStorageStruct.
		/// </summary>
		struct BaseOdometryLampStruct
		{
			duration_seconds_t OnSeconds;
			duration_seconds_t OffSeconds;
		};
	}
}
#endif
