#pragma once

namespace collide {
	struct ray_defs;
	class rq_results;

	// Owned by one stalker's planner for the lifetime of its current level.
	// A firing check uses the centre ray and four directions around it.
	class static_fire_rays {
		enum { slots = 5, max_hits = 8 };
		struct hit { float range; int element; };
		struct entry {
			Fvector start, dir;
			float range;
			unsigned count;
			hit hits[max_hits];
		};
		entry entries[slots];
		unsigned used, next;
	public:
		static_fire_rays() { clear(); }
		void clear() { used = next = 0; }
		bool replay(const ray_defs& ray, rq_results& results) const;
		void remember(const ray_defs& ray, rq_results& results);
	};
}
