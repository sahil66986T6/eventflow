import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { Ticket, Compass, Sparkles, Clock } from 'lucide-react';
import { apiFetch } from '../services/api';
import { RecommendationItem, Registration, WaitlistEntry } from '../types';
import { StatCard } from '../components/StatCard';
import { StatusBadge } from '../components/StatusBadge';
import { formatDateTime } from '../components/EventCard';

export const AttendeeDashboard: React.FC = () => {
  const [regs, setRegs] = useState<Registration[]>([]);
  const [waitlist, setWaitlist] = useState<WaitlistEntry[]>([]);
  const [recs, setRecs] = useState<RecommendationItem[]>([]);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    Promise.all([
      apiFetch<{ registrations: Registration[]; waitlist: WaitlistEntry[] }>('/api/registrations/mine'),
      apiFetch<{ recommendations: RecommendationItem[] }>('/api/recommendations'),
    ])
      .then(([r, rec]) => {
        setRegs(r.registrations);
        setWaitlist(r.waitlist);
        setRecs(rec.recommendations.slice(0, 3));
      })
      .finally(() => setLoading(false));
  }, []);

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading your dashboard...</div>;

  const confirmed = regs.filter((r) => r.status === 'CONFIRMED');
  const activeWaitlist = waitlist.filter((w) => w.status === 'WAITING');

  return (
    <div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-4">
        <div>
          <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Attendee Dashboard</h1>
          <p className="text-sm text-slate-500 dark:text-slate-400">Your upcoming passes, registrations, and personalized picks.</p>
        </div>
        <div className="flex gap-2">
          <Link to="/tickets" className="px-3.5 py-2 rounded-lg border border-slate-200 dark:border-slate-700 text-xs font-medium hover:bg-slate-100 dark:hover:bg-slate-800 flex items-center gap-1.5">
            <Ticket className="w-3.5 h-3.5" /> My QR Tickets
          </Link>
          <Link to="/events" className="px-3.5 py-2 rounded-lg bg-indigo-600 text-white text-xs font-medium hover:bg-indigo-700 flex items-center gap-1.5">
            <Compass className="w-3.5 h-3.5" /> Browse Events
          </Link>
        </div>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-3 gap-4">
        <StatCard label="Confirmed Tickets" value={confirmed.length} subtext="Ready with QR passes" icon={Ticket} tone="indigo" />
        <StatCard label="Waitlist Spots" value={activeWaitlist.length} subtext="Auto-promoted on cancellation" icon={Clock} tone="amber" />
        <StatCard label="Recommended Events" value={recs.length} subtext="Tailored to your interests" icon={Sparkles} tone="emerald" />
      </div>

      <div className="grid grid-cols-1 lg:grid-cols-2 gap-6">
        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <div className="flex items-center justify-between mb-4">
            <h2 className="text-sm font-semibold text-slate-900 dark:text-white">Upcoming & Active Passes</h2>
            <Link to="/registrations" className="text-xs text-indigo-600 dark:text-indigo-400 hover:underline">Manage →</Link>
          </div>
          {confirmed.length === 0 ? (
            <p className="py-6 text-center text-xs text-slate-500">No confirmed registrations yet.</p>
          ) : (
            <div className="space-y-3">
              {confirmed.slice(0, 4).map((r) => (
                <div key={r.id} className="p-3.5 rounded-xl border border-slate-100 dark:border-slate-800 flex items-center justify-between gap-3">
                  <div className="min-w-0">
                    <Link to={`/events/${r.eventId}`} className="text-sm font-medium text-slate-900 dark:text-white hover:text-indigo-600 truncate block">
                      {r.eventTitle}
                    </Link>
                    <p className="text-xs text-slate-500 mt-0.5">{formatDateTime(r.startTime)} · {r.venueName}</p>
                  </div>
                  <StatusBadge status={r.eventStatus} />
                </div>
              ))}
            </div>
          )}
        </div>

        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <div className="flex items-center justify-between mb-4">
            <h2 className="text-sm font-semibold text-slate-900 dark:text-white">Recommended For You</h2>
            <Link to="/recommendations" className="text-xs text-indigo-600 dark:text-indigo-400 hover:underline">See all →</Link>
          </div>
          <div className="space-y-3">
            {recs.map((rec) => (
              <Link
                key={rec.id}
                to={`/events/${rec.id}`}
                className="block p-3.5 rounded-xl border border-slate-100 dark:border-slate-800 hover:border-indigo-300 dark:hover:border-indigo-700"
              >
                <div className="flex items-center justify-between gap-2">
                  <span className="text-sm font-medium text-slate-900 dark:text-white">{rec.title}</span>
                  <span className="text-xs font-semibold text-emerald-600 dark:text-emerald-400">{rec.matchScore}% match</span>
                </div>
                <p className="text-xs text-indigo-600 dark:text-indigo-400 mt-0.5">{rec.reason}</p>
                <p className="text-xs text-slate-500 mt-1">{formatDateTime(rec.startTime)} · {rec.venueName}</p>
              </Link>
            ))}
          </div>
        </div>
      </div>
    </div>
  );
};
