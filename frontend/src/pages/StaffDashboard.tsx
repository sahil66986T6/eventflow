import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { QrCode, UserCheck, Calendar } from 'lucide-react';
import { apiFetch } from '../services/api';
import { AnalyticsData, EventItem } from '../types';
import { StatCard } from '../components/StatCard';
import { StatusBadge } from '../components/StatusBadge';
import { formatDateTime } from '../components/EventCard';

export const StaffDashboard: React.FC = () => {
  const [events, setEvents] = useState<EventItem[]>([]);
  const [analytics, setAnalytics] = useState<AnalyticsData | null>(null);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    Promise.all([
      apiFetch<{ events: EventItem[] }>('/api/events'),
      apiFetch<AnalyticsData>('/api/analytics'),
    ])
      .then(([ev, an]) => {
        setEvents(ev.events.filter((e) => e.status === 'ONGOING' || e.status === 'PUBLISHED'));
        setAnalytics(an);
      })
      .finally(() => setLoading(false));
  }, []);

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading staff operations...</div>;

  return (
    <div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-4">
        <div>
          <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Staff Operations Dashboard</h1>
          <p className="text-sm text-slate-500 dark:text-slate-400">Live event check-in, QR verification, and gate attendance.</p>
        </div>
        <Link to="/checkin" className="px-4 py-2 rounded-lg bg-indigo-600 text-white text-xs font-medium hover:bg-indigo-700 flex items-center gap-2 w-fit">
          <QrCode className="w-4 h-4" /> Open Check-in Desk
        </Link>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-3 gap-4">
        <StatCard label="Ongoing Events" value={analytics?.summary.ongoingEvents ?? 0} subtext="Active check-in gates" icon={Calendar} tone="indigo" />
        <StatCard label="Total Check-ins" value={analytics?.summary.totalCheckins ?? 0} subtext="Verified passes" icon={UserCheck} tone="emerald" />
        <StatCard label="Check-in Rate" value={`${analytics?.summary.checkinRate ?? 0}%`} subtext="Across confirmed tickets" icon={QrCode} tone="amber" />
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
        <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Active & Upcoming Check-in Queues</h2>
        <div className="space-y-3">
          {events.slice(0, 6).map((ev) => (
            <div key={ev.id} className="p-4 rounded-xl border border-slate-100 dark:border-slate-800 flex flex-col sm:flex-row sm:items-center justify-between gap-3">
              <div>
                <div className="flex items-center gap-2">
                  <span className="text-sm font-semibold text-slate-900 dark:text-white">{ev.title}</span>
                  <StatusBadge status={ev.status} />
                </div>
                <p className="text-xs text-slate-500 mt-1">{formatDateTime(ev.startTime)} · {ev.venueName} · {ev.totalSold} registered</p>
              </div>
              <Link
                to={`/checkin?eventId=${ev.id}`}
                className="px-3 py-1.5 rounded-lg bg-slate-100 dark:bg-slate-800 hover:bg-indigo-50 dark:hover:bg-indigo-950/50 text-xs font-medium text-indigo-600 dark:text-indigo-400 w-fit"
              >
                Manage Gate →
              </Link>
            </div>
          ))}
        </div>
      </div>
    </div>
  );
};
