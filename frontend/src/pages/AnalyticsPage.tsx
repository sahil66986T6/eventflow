import React, { useEffect, useState } from 'react';
import { Bar, Line } from 'react-chartjs-2';
import {
  Chart as ChartJS,
  CategoryScale,
  LinearScale,
  BarElement,
  PointElement,
  LineElement,
  Tooltip,
  Legend,
} from 'chart.js';
import { DollarSign, Ticket, UserCheck, Calendar } from 'lucide-react';
import { apiFetch } from '../services/api';
import { AnalyticsData } from '../types';
import { StatCard } from '../components/StatCard';
import { StatusBadge } from '../components/StatusBadge';

ChartJS.register(CategoryScale, LinearScale, BarElement, PointElement, LineElement, Tooltip, Legend);

export const AnalyticsPage: React.FC = () => {
  const [data, setData] = useState<AnalyticsData | null>(null);
  const [loading, setLoading] = useState(true);

  useEffect(() => {
    apiFetch<AnalyticsData>('/api/analytics')
      .then(setData)
      .finally(() => setLoading(false));
  }, []);

  if (loading || !data) return <div className="py-12 text-center text-sm text-slate-500">Computing live database analytics...</div>;

  const s = data.summary;

  return (
    <div className="space-y-6">
      <div>
        <h1 className="text-2xl font-bold text-slate-900 dark:text-white tracking-tight">Analytics & Revenue</h1>
        <p className="text-sm text-slate-500 dark:text-slate-400">Real-time metrics aggregated directly from SQLite records.</p>
      </div>

      <div className="grid grid-cols-1 sm:grid-cols-2 lg:grid-cols-4 gap-4">
        <StatCard label="Total Revenue" value={`$${s.totalRevenue.toLocaleString()}`} icon={DollarSign} tone="emerald" />
        <StatCard label="Confirmed Registrations" value={s.totalRegistrations} icon={Ticket} tone="indigo" />
        <StatCard label="Attendance Check-ins" value={`${s.totalCheckins} (${s.checkinRate}%)`} icon={UserCheck} tone="amber" />
        <StatCard label="Total Events" value={s.totalEvents} subtext={`${s.completedEvents} completed`} icon={Calendar} tone="slate" />
      </div>

      <div className="grid grid-cols-1 lg:grid-cols-2 gap-6">
        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Registration Timeline</h2>
          <div className="h-64">
            <Line
              data={{
                labels: data.regTimeline.map((d) => d.date),
                datasets: [{
                  label: 'Registrations',
                  data: data.regTimeline.map((d) => d.count),
                  borderColor: '#4f46e5',
                  backgroundColor: 'rgba(79,70,229,0.12)',
                  tension: 0.3,
                }],
              }}
              options={{ responsive: true, maintainAspectRatio: false }}
            />
          </div>
        </div>

        <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
          <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Revenue by Category</h2>
          <div className="h-64">
            <Bar
              data={{
                labels: data.byCategory.map((c) => c.category),
                datasets: [{
                  label: 'Revenue ($)',
                  data: data.byCategory.map((c) => c.revenue),
                  backgroundColor: '#10b981',
                  borderRadius: 6,
                }],
              }}
              options={{ responsive: true, maintainAspectRatio: false }}
            />
          </div>
        </div>
      </div>

      <div className="bg-white dark:bg-slate-900 border border-slate-200 dark:border-slate-800 rounded-xl p-5 shadow-sm">
        <h2 className="text-sm font-semibold text-slate-900 dark:text-white mb-4">Top Performing Events</h2>
        <div className="overflow-x-auto">
          <table className="w-full text-left text-xs">
            <thead>
              <tr className="border-b border-slate-200 dark:border-slate-800 text-slate-500">
                <th className="py-2.5 pr-4 font-medium">Event</th>
                <th className="py-2.5 pr-4 font-medium">Category</th>
                <th className="py-2.5 pr-4 font-medium">Status</th>
                <th className="py-2.5 pr-4 font-medium">Registrations</th>
                <th className="py-2.5 pr-4 font-medium">Check-ins</th>
                <th className="py-2.5 font-medium text-right">Revenue</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-100 dark:divide-slate-800">
              {data.topEvents.map((ev) => (
                <tr key={ev.id}>
                  <td className="py-2.5 pr-4 font-medium text-slate-900 dark:text-white">{ev.title}</td>
                  <td className="py-2.5 pr-4 text-slate-500">{ev.category}</td>
                  <td className="py-2.5 pr-4"><StatusBadge status={ev.status} /></td>
                  <td className="py-2.5 pr-4">{ev.registrations} / {ev.maxCapacity}</td>
                  <td className="py-2.5 pr-4">{ev.checkins}</td>
                  <td className="py-2.5 text-right font-semibold">${ev.revenue.toLocaleString()}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </div>
    </div>
  );
};
