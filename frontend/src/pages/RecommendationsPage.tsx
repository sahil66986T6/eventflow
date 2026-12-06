import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { Sparkles, Calendar, MapPin } from 'lucide-react';
import { apiFetch } from '../services/api';
import { RecommendationItem } from '../types';
import { formatDateTime } from '../components/EventCard';

export const RecommendationsPage: React.FC = () => {
  const [recs, setRecs] = useState<RecommendationItem[]>([]);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    apiFetch<{ recommendations: RecommendationItem[] }>('/api/recommendations')
      .then((res) => setRecs(res.recommendations))
      .finally(() => setLoading(false));
  }, []);

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Generating recommendations...</div>;

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Event Recommendations</h1>
        <p className="text-sm text-slate-500 dark:text-slate-400">Curated based on your registration history, categories, and availability.</p>
      </div>

      <div className="grid grid-cols-1 md:grid-cols-2 lg:grid-cols-3 gap-5">
        {recs.map((r) => (
          <Link
            key={r.id}
            to={`/events/${r.id}`}
            className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl overflow-hidden shadow-sm hover:border-indigo-400 transition-all flex flex-col"
          >
            <img src={r.imageUrl || '/images/events/tech.svg'} alt={r.title} className="h-40 w-full object-cover" />
            <div className="p-5 flex-1 flex flex-col">
              <div className="flex items-center justify-between text-xs mb-2">
                <span className="inline-flex items-center gap-1 text-indigo-600 dark:text-indigo-400 font-semibold">
                  <Sparkles className="w-3.5 h-3.5" /> {r.matchScore}% match
                </span>
                <span className="text-slate-500 font-medium">${r.minPrice}+</span>
              </div>
              <h3 className="text-base font-bold text-slate-900 dark:text-white">{r.title}</h3>
              <p className="text-xs text-emerald-600 dark:text-emerald-400 mt-1">{r.reason}</p>
              <p className="text-xs text-slate-500 mt-2 line-clamp-2 flex-1">{r.description}</p>
              <div className="mt-4 pt-3 border-t border-slate-100 dark:border-slate-800 text-xs text-slate-500 space-y-1">
                <p className="flex items-center gap-1.5"><Calendar className="w-3.5 h-3.5" /> {formatDateTime(r.startTime)}</p>
                <p className="flex items-center gap-1.5"><MapPin className="w-3.5 h-3.5" /> {r.venueName}</p>
              </div>
            </div>
          </Link>
        ))}
      </div>
    </div>
  );
};
