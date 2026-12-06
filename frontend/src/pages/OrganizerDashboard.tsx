import React, { useEffect, useState } from 'react';
import { Link } from 'react-router-dom';
import { PlusCircle, Calendar, DollarSign, Users, Building2 } from 'lucide-react';
import { apiFetch } from '../services/api';
import { AnalyticsData, EventItem } from '../types';
import { StatCard } from '../components/StatCard';
import { StatusBadge } from '../components/StatusBadge';
import { formatDateTime } from '../components/EventCard';

export const OrganizerDashboard: React.FC = () => {
  const [events, setEvents] = useState<EventItem[]>([]);
  const [analytics, setAnalytics] = useState<AnalyticsData | null>(null);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    Promise.all([
      apiFetch<{ events: EventItem[] }>('/api/events?mine=true'),
      apiFetch<AnalyticsData>('/api/analytics'),
    ])
      .then(([ev, an]) => {
        setEvents(ev.events);
        setAnalytics(an);
      })
      .finally(() => setLoading(false));
  }, []);

  if (loading) return <div className="py-12 text-center text-sm text-slate-500">Loading organizer workspace...</div>;

  const mySold = events.reduce((acc, e) => acc + e.totalSold, 0);

  return (
    <div className="space-y-6">
      <div className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-4">
        <div>
          <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Organizer Dashboard</h1>
          <p className="text-sm text-slate-500 dark:text-slate-400">Manage your event lifecycle, capacities, and ticket sales.</p>
        </div>
        <div className="flex gap-2">
          <Link to="/venues" className="px-3.5 py-2 rounded-lg border border-slate-200 dark:border-slate-700 text-xs font-medium hover:bg-slate-100 dark:hover:bg-slate-800 flex items-center gap-1.5">
            <Building2 className="w-3.5 h-3.5" /> Venues
          </Link>
          <Link to="/events/create" className="px-3.5 py-2 rounded-lg bg-indigo-600 text-white text-xs font-medium hover:bg-indigo-700 flex items-center gap-1.5">
            <PlusCircle className="w-3.5 h-3.5" /> Create Event
          </Link>
        </div>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4">
        <StatCard label="My Events" value={events.length} subtext="Created by you" icon={Calendar} tone="indigo" />
        <StatCard label="My Tickets Sold" value={mySold} subtext="Across your events" icon={Users} tone="emerald" />
        <StatCard label="Platform Revenue" value={`$${(analytics?.summary.totalRevenue ?? 0).toLocaleString()}`} subtext="Confirmed sales" icon={DollarSign} tone="amber" />
        <StatCard label="Active Waitlist" value={analytics?.summary.totalWaitlist ?? 0} subtext="Auto-promotion enabled" icon={Users} tone="indigo" />
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
        <div className="flex items-center justify-between mb-4">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white">Your Managed Events</h2>
          <Link to="/analytics" className="text-xs text-indigo-600 dark:text-indigo-400 hover:underline">Full Analytics →</Link>
        </div>
        {events.length === 0 ? (
          <p className="py-8 text-center text-sm text-slate-500">You have not created any events yet.</p>
        ) : (
          <div className="overflow-x-auto">
            <table className="w-full text-left text-xs">
              <thead>
                <tr className="border-b border-slate-200 dark:border-slate-800 text-slate-500">
                  <th className="py-2.5 pr-4 font-medium">Event</th>
                  <th className="py-2.5 pr-4 font-medium">Status</th>
                  <th className="py-2.5 pr-4 font-medium">Venue</th>
                  <th className="py-2.5 pr-4 font-medium">Schedule</th>
                  <th className="py-2.5 pr-4 font-medium">Capacity</th>
                  <th className="py-2.5 font-medium text-right">Actions</th>
                </tr>
              </thead>
              <tbody className="divide-y divide-slate-100 dark:divide-slate-800">
                {events.map((ev) => (
                  <tr key={ev.id}>
                    <td className="py-3 pr-4 font-medium text-slate-900 dark:text-white">{ev.title}</td>
                    <td className="py-3 pr-4"><StatusBadge status={ev.status} /></td>
                    <td className="py-3 pr-4 text-slate-600 dark:text-slate-300">{ev.venueName}</td>
                    <td className="py-3 pr-4 text-slate-500">{formatDateTime(ev.startTime)}</td>
                    <td className="py-3 pr-4 text-slate-700 dark:text-slate-300">{ev.totalSold} / {ev.maxCapacity}</td>
                    <td className="py-3 text-right space-x-2">
                      <Link to={`/events/${ev.id}`} className="text-indigo-600 dark:text-indigo-400 hover:underline">View</Link>
                      <Link to={`/events/${ev.id}/edit`} className="text-slate-600 dark:text-slate-300 hover:underline">Edit</Link>
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </div>
        )}
      </div>
    </div>
  );
};
